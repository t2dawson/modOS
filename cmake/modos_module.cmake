# =============================================================================
# cmake/modos_module.cmake
#
# Unified multi-language module definition system for modOS.
#
# Enforces strict 5-layer isolation (LAYER 0..4) by attaching ONLY the staged
# include directory (${CMAKE_BINARY_DIR}/modos_inc/layer<N>) permitted for each
# module's layer, preventing upward includes at compile time.
#
# Supports:
#   - C      (.c)   via arm-none-eabi-gcc
#   - C++20  (.cpp) via arm-none-eabi-g++ (-std=c++20 -fno-exceptions -fno-rtti)
#   - Rust   (.rs)  via rustc (--crate-type=staticlib --target=thumbv7m-none-eabi -C panic=abort)
#   - ASM    (.s/.S)
#
# Tracks every active module in global property MODOS_ACTIVE_MODULES so
# cmake/modos_config.cmake automatically emits #define MOD_MODULE_<UPPER_NAME> 1
# into ${CMAKE_BINARY_DIR}/modos_inc/modos_autoconf.h.
# =============================================================================

include_guard(GLOBAL)

# Default Rust target triple for Cortex-M3; board/arch modules may override.
if(NOT DEFINED MODOS_RUST_TARGET)
    set(MODOS_RUST_TARGET "thumbv7m-none-eabi")
endif()

# -----------------------------------------------------------------------------
# Stage Per-Layer Include Trees (${CMAKE_BINARY_DIR}/modos_inc/layer0..layer4)
#
# Each staged directory contains ONLY symlinks to the contract subdirectories
# allowed for that layer plus a symlink to the generated modos_autoconf.h:
#   layer0: include/arch
#   layer1: include/hal
#   layer2: include/hal, include/kernel/internal, include/kernel/public
#   layer3: include/hal, include/kernel/internal, include/kernel/public
#   layer4: include/kernel/public ONLY (physical isolation from L0/L1/L2 internal)
# -----------------------------------------------------------------------------
function(modos_init_layer_staging)
    set(_inc_root "${CMAKE_BINARY_DIR}/modos_inc")
    set(_autoconf "${_inc_root}/modos_autoconf.h")

    # Create placeholder modos_autoconf.h so symlinks remain valid before final emit.
    file(MAKE_DIRECTORY "${_inc_root}")
    if(NOT EXISTS "${_autoconf}")
        file(WRITE "${_autoconf}" "/* Placeholder generated during CMake configure. */\n")
    endif()

    # Layer 0: arch/*.h (runtime.h, irq.h, module_abi.h) only
    file(MAKE_DIRECTORY "${_inc_root}/layer0")
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/arch"
        "${_inc_root}/layer0/arch" SYMBOLIC)
    file(CREATE_LINK "${_autoconf}"
        "${_inc_root}/layer0/modos_autoconf.h" SYMBOLIC)

    # Layer 1: arch/module_abi.h + hal/*.h (Layer 0 dirs attached via modos_layer1_iface)
    file(MAKE_DIRECTORY "${_inc_root}/layer1")
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/arch"
        "${_inc_root}/layer1/arch" SYMBOLIC)
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/hal"
        "${_inc_root}/layer1/hal" SYMBOLIC)
    file(CREATE_LINK "${_autoconf}"
        "${_inc_root}/layer1/modos_autoconf.h" SYMBOLIC)

    # Layer 2: arch/ (runtime.h, irq.h, module_abi.h), hal/*.h, kernel/internal, kernel/public
    file(MAKE_DIRECTORY "${_inc_root}/layer2/kernel")
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/arch"
        "${_inc_root}/layer2/arch" SYMBOLIC)
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/hal"
        "${_inc_root}/layer2/hal" SYMBOLIC)
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/kernel/internal"
        "${_inc_root}/layer2/kernel/internal" SYMBOLIC)
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/kernel/public"
        "${_inc_root}/layer2/kernel/public" SYMBOLIC)
    file(CREATE_LINK "${_autoconf}"
        "${_inc_root}/layer2/modos_autoconf.h" SYMBOLIC)

    # Layer 3: arch/module_abi.h, hal/*.h, kernel/internal, kernel/public
    file(MAKE_DIRECTORY "${_inc_root}/layer3/kernel")
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/arch"
        "${_inc_root}/layer3/arch" SYMBOLIC)
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/hal"
        "${_inc_root}/layer3/hal" SYMBOLIC)
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/kernel/internal"
        "${_inc_root}/layer3/kernel/internal" SYMBOLIC)
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/kernel/public"
        "${_inc_root}/layer3/kernel/public" SYMBOLIC)
    file(CREATE_LINK "${_autoconf}"
        "${_inc_root}/layer3/modos_autoconf.h" SYMBOLIC)

    # Layer 4: kernel/public/*.h ONLY (blocks kernel/internal, hal, arch, soc, boards)
    file(MAKE_DIRECTORY "${_inc_root}/layer4/kernel")
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/kernel/public"
        "${_inc_root}/layer4/kernel/public" SYMBOLIC)
    file(CREATE_LINK "${_autoconf}"
        "${_inc_root}/layer4/modos_autoconf.h" SYMBOLIC)

    # Per-layer INTERFACE targets enforce include boundaries at generation time.
    foreach(_lvl IN ITEMS 0 1 2 3 4)
        if(NOT TARGET "modos_layer${_lvl}_iface")
            add_library("modos_layer${_lvl}_iface" INTERFACE)
            target_include_directories("modos_layer${_lvl}_iface" INTERFACE
                "${_inc_root}/layer${_lvl}"
            )
        endif()
    endforeach()

    # Public API alias for Layer 4 applications (compatible with modos_public_api).
    if(NOT TARGET modos_public_api)
        add_library(modos_public_api INTERFACE)
        target_link_libraries(modos_public_api INTERFACE modos_layer4_iface)
    endif()
endfunction()

# Helper: sanitize module name into an uppercase C identifier suffix.
function(_modos_normalize_macro_name raw_name out_var)
    string(REGEX REPLACE "[^A-Za-z0-9]" "_" _clean "${raw_name}")
    string(TOUPPER "${_clean}" _upper)
    set(${out_var} "${_upper}" PARENT_SCOPE)
endfunction()

# -----------------------------------------------------------------------------
# modos_define_module(
#     NAME <name>
#     LAYER <0..4>
#     [ALLOW_DYNAMIC <TRUE|FALSE>]
#     [SOURCES <files...>]
#     [INCLUDE_DIRS <dirs...>]
# )
#
# Core module registration primitive called directly for single-file modules
# or via the named category wrappers below (modos_define_arch, etc.).
# -----------------------------------------------------------------------------
function(modos_define_module)
    cmake_parse_arguments(MOD
        ""
        "NAME;LAYER;ALLOW_DYNAMIC"
        "SOURCES;INCLUDE_DIRS"
        ${ARGN}
    )

    if(NOT MOD_NAME)
        message(FATAL_ERROR "modos_define_module: missing required argument NAME.")
    endif()
    if(NOT DEFINED MOD_LAYER OR NOT MOD_LAYER MATCHES "^[0-4]$")
        message(FATAL_ERROR "modos_define_module(${MOD_NAME}): LAYER must be 0, 1, 2, 3, or 4.")
    endif()

    # Default ALLOW_DYNAMIC based on layer policy if caller omitted it.
    if(NOT DEFINED MOD_ALLOW_DYNAMIC)
        if(MOD_LAYER GREATER_EQUAL 3)
            set(MOD_ALLOW_DYNAMIC TRUE)
        else()
            set(MOD_ALLOW_DYNAMIC FALSE)
        endif()
    endif()

    # Determine active link mode injected by modos_add_module (defaults to STATIC).
    if(DEFINED _MODOS_CURRENT_LINK_MODE AND NOT "${_MODOS_CURRENT_LINK_MODE}" STREQUAL "")
        set(_link_mode "${_MODOS_CURRENT_LINK_MODE}")
    else()
        set(_link_mode "STATIC")
    endif()

    # Register active module macro (MOD_MODULE_<UPPER_NAME>=1 in modos_autoconf.h).
    _modos_normalize_macro_name("${MOD_NAME}" _upper_name)
    set_property(GLOBAL APPEND PROPERTY MODOS_ACTIVE_MODULES "${_upper_name}")
    set_property(GLOBAL APPEND PROPERTY "MODOS_LAYER${MOD_LAYER}_MODULES" "${MOD_NAME}")

    set(_target "modos_${MOD_NAME}")

    # Partition sources into C/C++/ASM vs Rust (.rs) files.
    set(_native_srcs "")
    set(_rust_srcs "")
    set(_has_cxx FALSE)
    foreach(_src IN LISTS MOD_SOURCES)
        get_filename_component(_ext "${_src}" EXT)
        string(TOLOWER "${_ext}" _ext_lower)
        if(_ext_lower STREQUAL ".rs")
            list(APPEND _rust_srcs "${_src}")
        else()
            list(APPEND _native_srcs "${_src}")
            if(_ext_lower STREQUAL ".cpp" OR _ext_lower STREQUAL ".cc" OR _ext_lower STREQUAL ".cxx")
                set(_has_cxx TRUE)
            endif()
        endif()
    endforeach()

    # Compile any Rust (.rs) sources via rustc into freestanding staticlibs.
    set(_rust_libs "")
    if(_rust_srcs)
        find_program(MODOS_RUSTC rustc)
        if(NOT MODOS_RUSTC)
            message(FATAL_ERROR
                "Module '${MOD_NAME}' contains Rust sources (${_rust_srcs}), but 'rustc' was not found in PATH.")
        endif()

        set(_rs_idx 0)
        foreach(_rs_file IN LISTS _rust_srcs)
            get_filename_component(_rs_abs "${_rs_file}" ABSOLUTE)
            set(_rs_out "${CMAKE_CURRENT_BINARY_DIR}/lib${_target}_rs_${_rs_idx}.a")
            set(_rs_flags
                --crate-type=staticlib
                --target=${MODOS_RUST_TARGET}
                -C panic=abort
            )
            if(_link_mode STREQUAL "DYNAMIC")
                list(APPEND _rs_flags --cfg modos_build_dynamic)
            endif()

            add_custom_command(
                OUTPUT "${_rs_out}"
                COMMAND "${MODOS_RUSTC}" ${_rs_flags} -o "${_rs_out}" "${_rs_abs}"
                DEPENDS "${_rs_abs}"
                COMMENT "Compiling Rust module ${MOD_NAME} (${_rs_file})"
                VERBATIM
            )

            set(_rs_build_tgt "${_target}_rs_build_${_rs_idx}")
            add_custom_target("${_rs_build_tgt}" DEPENDS "${_rs_out}")

            set(_rs_imp_tgt "${_target}_rs_${_rs_idx}")
            add_library("${_rs_imp_tgt}" STATIC IMPORTED GLOBAL)
            set_target_properties("${_rs_imp_tgt}" PROPERTIES
                IMPORTED_LOCATION "${_rs_out}"
            )
            add_dependencies("${_rs_imp_tgt}" "${_rs_build_tgt}")
            list(APPEND _rust_libs "${_rs_imp_tgt}")
            math(EXPR _rs_idx "${_rs_idx} + 1")
        endforeach()
    endif()

    # -------------------------------------------------------------------------
    # Link Mode: STATIC vs DYNAMIC
    # -------------------------------------------------------------------------
    if(_link_mode STREQUAL "DYNAMIC")
        # Enforce strict layer policy: Layer 0/1 are strictly STATIC; Layer 2 requires opt-in.
        if(MOD_LAYER LESS 2)
            message(FATAL_ERROR
                "Module '${MOD_NAME}' is in Layer ${MOD_LAYER} and cannot be built DYNAMIC. "
                "Layer 0 and Layer 1 modules are strictly STATIC.")
        endif()
        if(NOT MOD_ALLOW_DYNAMIC)
            message(FATAL_ERROR
                "Module '${MOD_NAME}' (Layer ${MOD_LAYER}) sets ALLOW_DYNAMIC FALSE "
                "and cannot be selected as DYNAMIC in .conf.")
        endif()
        if(NOT _native_srcs AND NOT _rust_libs)
            message(FATAL_ERROR
                "DYNAMIC module '${MOD_NAME}' has no compilable sources.")
        endif()

        # Emit relocatable/user ELF into rootfs/modules (L2/L3) or rootfs/bin (L4).
        if(MOD_LAYER EQUAL 4)
            set(_out_dir "${CMAKE_BINARY_DIR}/rootfs/bin")
        else()
            set(_out_dir "${CMAKE_BINARY_DIR}/rootfs/modules")
        endif()
        file(MAKE_DIRECTORY "${_out_dir}")

        if(_native_srcs)
            add_executable("${_target}" ${_native_srcs})
        else()
            set(_dyn_stub "${CMAKE_CURRENT_BINARY_DIR}/${_target}_dyn_stub.c")
            file(WRITE "${_dyn_stub}" "typedef int modos_dyn_stub_t;\n")
            add_executable("${_target}" "${_dyn_stub}")
        endif()

        target_compile_definitions("${_target}" PRIVATE MODOS_BUILD_DYNAMIC=1)
        target_link_libraries("${_target}" PRIVATE
            "modos_layer${MOD_LAYER}_iface"
            ${_rust_libs}
        )
        if(MOD_INCLUDE_DIRS)
            target_include_directories("${_target}" PRIVATE ${MOD_INCLUDE_DIRS})
        endif()

        # C++20 freestanding flags (-fno-exceptions -fno-rtti) when .cpp files are present.
        if(_has_cxx)
            target_compile_options("${_target}" PRIVATE
                $<$<COMPILE_LANGUAGE:CXX>:-std=c++20 -fno-exceptions -fno-rtti>
            )
        endif()

        # Auto-include generated modos_autoconf.h for C/C++ translation units.
        target_compile_options("${_target}" PRIVATE
            "$<$<OR:$<COMPILE_LANGUAGE:C>,$<COMPILE_LANGUAGE:CXX>>:SHELL:-include ${CMAKE_BINARY_DIR}/modos_inc/modos_autoconf.h>"
        )

        # Layer 2/3 dynamic modules link as relocatable ELFs (-r); Layer 4 as standalone ELFs.
        if(MOD_LAYER LESS 4)
            target_link_options("${_target}" PRIVATE -nostdlib -r)
        else()
            target_link_options("${_target}" PRIVATE -nostdlib)
        endif()

        set_target_properties("${_target}" PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${_out_dir}"
            OUTPUT_NAME "${MOD_NAME}.elf"
            SUFFIX ""
        )

        set_property(GLOBAL APPEND PROPERTY MODOS_DYNAMIC_TARGETS "${_target}")

    elseif(_link_mode STREQUAL "STATIC")
        if(NOT _native_srcs AND NOT _rust_libs)
            # Header-only module (e.g., soc register headers or board config/linker script).
            add_library("${_target}" INTERFACE)
            if(MOD_INCLUDE_DIRS)
                target_include_directories("${_target}" INTERFACE ${MOD_INCLUDE_DIRS})
            endif()
        elseif(_native_srcs)
            add_library("${_target}" STATIC ${_native_srcs})
            target_link_libraries("${_target}" PRIVATE
                "modos_layer${MOD_LAYER}_iface"
                ${_rust_libs}
            )
            if(MOD_INCLUDE_DIRS)
                target_include_directories("${_target}" PRIVATE ${MOD_INCLUDE_DIRS})
            endif()
            if(_has_cxx)
                target_compile_options("${_target}" PRIVATE
                    $<$<COMPILE_LANGUAGE:CXX>:-std=c++20 -fno-exceptions -fno-rtti>
                )
            endif()
            target_compile_options("${_target}" PRIVATE
                "$<$<OR:$<COMPILE_LANGUAGE:C>,$<COMPILE_LANGUAGE:CXX>>:SHELL:-include ${CMAKE_BINARY_DIR}/modos_inc/modos_autoconf.h>"
            )

            # Layer 0 (vector table/.isr_vector) and Layers 2/3/4 (.mod_init.* constructors &
            # weak main()) link under --whole-archive so unreferenced entries are preserved.
            if(MOD_LAYER EQUAL 1)
                set_property(GLOBAL APPEND PROPERTY MODOS_STATIC_LIBS "${_target}")
            else()
                set_property(GLOBAL APPEND PROPERTY MODOS_WHOLE_ARCHIVE_LIBS "${_target}")
            endif()
            foreach(_rl IN LISTS _rust_libs)
                set_property(GLOBAL APPEND PROPERTY MODOS_WHOLE_ARCHIVE_LIBS "${_rl}")
            endforeach()
        else()
            # Pure Rust staticlib module.
            add_library("${_target}" INTERFACE)
            target_link_libraries("${_target}" INTERFACE ${_rust_libs})
            foreach(_rl IN LISTS _rust_libs)
                set_property(GLOBAL APPEND PROPERTY MODOS_WHOLE_ARCHIVE_LIBS "${_rl}")
            endforeach()
        endif()
    else()
        message(FATAL_ERROR
            "modos_define_module(${MOD_NAME}): invalid link mode '${_link_mode}' (expected STATIC or DYNAMIC).")
    endif()
endfunction()

# =============================================================================
# Named Category Wrappers (Built on modos_define_module)
# =============================================================================

# Layer 0: CPU Architecture (strictly STATIC). Exports headers to Layer 0 & Layer 1.
function(modos_define_arch)
    cmake_parse_arguments(ARG "" "NAME" "SOURCES;INCLUDE_DIRS" ${ARGN})
    if(NOT ARG_INCLUDE_DIRS)
        set(ARG_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
    target_include_directories(modos_layer0_iface INTERFACE ${ARG_INCLUDE_DIRS})
    target_include_directories(modos_layer1_iface INTERFACE ${ARG_INCLUDE_DIRS})
    list(GET ARG_INCLUDE_DIRS 0 _arch_primary_inc)
    set_property(GLOBAL PROPERTY MODOS_ARCH_INC_DIR "${_arch_primary_inc}")
    set_property(GLOBAL PROPERTY MODOS_HAS_ARCH TRUE)
    modos_define_module(
        NAME "${ARG_NAME}"
        LAYER 0
        ALLOW_DYNAMIC FALSE
        SOURCES ${ARG_SOURCES}
    )
endfunction()

# Layer 0: SoC Registers & Stateless Primitives (strictly STATIC). Exports to Layer 0 & Layer 1.
function(modos_define_soc)
    cmake_parse_arguments(ARG "" "NAME" "SOURCES;INCLUDE_DIRS" ${ARGN})
    if(NOT ARG_INCLUDE_DIRS)
        set(ARG_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
    target_include_directories(modos_layer0_iface INTERFACE ${ARG_INCLUDE_DIRS})
    target_include_directories(modos_layer1_iface INTERFACE ${ARG_INCLUDE_DIRS})
    list(GET ARG_INCLUDE_DIRS 0 _soc_primary_inc)
    set_property(GLOBAL PROPERTY MODOS_SOC_INC_DIR "${_soc_primary_inc}")
    set_property(GLOBAL PROPERTY MODOS_HAS_SOC TRUE)
    modos_define_module(
        NAME "${ARG_NAME}"
        LAYER 0
        ALLOW_DYNAMIC FALSE
        SOURCES ${ARG_SOURCES}
    )
endfunction()

# Layer 0: Board Config & Linker Script (strictly STATIC). Captures LINKER_SCRIPT & BOARD_CONFIG_H.
function(modos_define_board)
    cmake_parse_arguments(ARG "" "NAME;LINKER_SCRIPT;BOARD_CONFIG_H" "SOURCES;INCLUDE_DIRS" ${ARGN})
    if(NOT ARG_INCLUDE_DIRS)
        set(ARG_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
    if(ARG_LINKER_SCRIPT)
        get_filename_component(_ld_abs "${ARG_LINKER_SCRIPT}" ABSOLUTE)
        set_property(GLOBAL PROPERTY MODOS_LINKER_SCRIPT "${_ld_abs}")
    endif()
    if(ARG_BOARD_CONFIG_H)
        get_filename_component(_bcfg_abs "${ARG_BOARD_CONFIG_H}" ABSOLUTE)
        set_property(GLOBAL PROPERTY MODOS_BOARD_CONFIG_H "${_bcfg_abs}")
    endif()
    target_include_directories(modos_layer0_iface INTERFACE ${ARG_INCLUDE_DIRS})
    target_include_directories(modos_layer1_iface INTERFACE ${ARG_INCLUDE_DIRS})
    list(GET ARG_INCLUDE_DIRS 0 _board_primary_inc)
    set_property(GLOBAL PROPERTY MODOS_BOARD_INC_DIR "${_board_primary_inc}")
    set_property(GLOBAL PROPERTY MODOS_HAS_BOARD TRUE)
    modos_define_module(
        NAME "${ARG_NAME}"
        LAYER 0
        ALLOW_DYNAMIC FALSE
        SOURCES ${ARG_SOURCES}
    )
endfunction()

# Layer 0: Language-Agnostic Runtime Startup (Assembly, C, C++20, or Rust; strictly STATIC).
function(modos_define_runtime)
    cmake_parse_arguments(ARG "" "NAME" "SOURCES;INCLUDE_DIRS" ${ARGN})
    set_property(GLOBAL PROPERTY MODOS_HAS_RUNTIME TRUE)
    modos_define_module(
        NAME "${ARG_NAME}"
        LAYER 0
        ALLOW_DYNAMIC FALSE
        SOURCES ${ARG_SOURCES}
        INCLUDE_DIRS ${ARG_INCLUDE_DIRS}
    )
endfunction()

# Layer 1: Hardware Abstraction Layer Unit (strictly STATIC).
function(modos_define_hal)
    cmake_parse_arguments(ARG "" "NAME" "SOURCES;INCLUDE_DIRS" ${ARGN})
    modos_define_module(
        NAME "${ARG_NAME}"
        LAYER 1
        ALLOW_DYNAMIC FALSE
        SOURCES ${ARG_SOURCES}
        INCLUDE_DIRS ${ARG_INCLUDE_DIRS}
    )
endfunction()

# Layer 2: Kernel Core / Subsystem (defaults ALLOW_DYNAMIC FALSE; subsystems may opt in).
function(modos_define_kernel)
    cmake_parse_arguments(ARG "" "NAME;ALLOW_DYNAMIC" "SOURCES;INCLUDE_DIRS" ${ARGN})
    if(NOT DEFINED ARG_ALLOW_DYNAMIC)
        set(ARG_ALLOW_DYNAMIC FALSE)
    endif()
    modos_define_module(
        NAME "${ARG_NAME}"
        LAYER 2
        ALLOW_DYNAMIC "${ARG_ALLOW_DYNAMIC}"
        SOURCES ${ARG_SOURCES}
        INCLUDE_DIRS ${ARG_INCLUDE_DIRS}
    )
endfunction()

# Layer 3: Device Driver (defaults ALLOW_DYNAMIC TRUE).
function(modos_define_driver)
    cmake_parse_arguments(ARG "" "NAME;ALLOW_DYNAMIC" "SOURCES;INCLUDE_DIRS" ${ARGN})
    if(NOT DEFINED ARG_ALLOW_DYNAMIC)
        set(ARG_ALLOW_DYNAMIC TRUE)
    endif()
    modos_define_module(
        NAME "${ARG_NAME}"
        LAYER 3
        ALLOW_DYNAMIC "${ARG_ALLOW_DYNAMIC}"
        SOURCES ${ARG_SOURCES}
        INCLUDE_DIRS ${ARG_INCLUDE_DIRS}
    )
endfunction()

# Layer 4: User Application / Microkernel Service (defaults ALLOW_DYNAMIC TRUE).
function(modos_define_app)
    cmake_parse_arguments(ARG "" "NAME;ALLOW_DYNAMIC" "SOURCES;INCLUDE_DIRS" ${ARGN})
    if(NOT DEFINED ARG_ALLOW_DYNAMIC)
        set(ARG_ALLOW_DYNAMIC TRUE)
    endif()
    modos_define_module(
        NAME "${ARG_NAME}"
        LAYER 4
        ALLOW_DYNAMIC "${ARG_ALLOW_DYNAMIC}"
        SOURCES ${ARG_SOURCES}
        INCLUDE_DIRS ${ARG_INCLUDE_DIRS}
    )
endfunction()
