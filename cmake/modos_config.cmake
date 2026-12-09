# =============================================================================
# cmake/modos_config.cmake
#
# Declarative .conf configuration engine and autoconf header emitter for modOS.
#
# Configuration Precedence (highest to lowest):
#   1. CLI -D overrides passed to cmake (snapshotted before loading .conf)
#   2. Top-level master .conf (-DMOD_CONFIG=...) and modos_include() fragments
#   3. Optional module default.conf files via modos_set_default()
#   4. Safe opt-in global defaults (MOD_KERNEL="none", features OFF)
#
# Two-Phase Module Processing:
#   Phase 1 (modos_load_config): parses .conf files and queues modules via
#           modos_add_module() so MOD_KERNEL, CPU_FLAGS, and CONFIG_* settle
#           regardless of board/profile include order.
#   Phase 2 (modos_finalize_config): materializes queued modules, enforces
#           dependency/capability/privilege guards, and emits
#           ${CMAKE_BINARY_DIR}/modos_inc/modos_autoconf.h.
# =============================================================================

include_guard(GLOBAL)
include("${CMAKE_SOURCE_DIR}/cmake/modos_module.cmake")

# -----------------------------------------------------------------------------
# modos_set_default(<var> <val>)
#
# Sets <var> to <val> ONLY if <var> has not already been defined by CLI -D,
# the user's master .conf, or an earlier configuration statement.
# -----------------------------------------------------------------------------
macro(modos_set_default _var _val)
    if(NOT DEFINED "${_var}" AND NOT DEFINED CACHE{${_var}})
        set("${_var}" "${_val}")
    endif()
endmacro()

# -----------------------------------------------------------------------------
# modos_include(<relative_path>)
#
# Includes a composable .conf fragment resolved relative to CMAKE_SOURCE_DIR
# (or as an absolute path for out-of-tree configurations).
# -----------------------------------------------------------------------------
macro(modos_include _rel_path)
    if(IS_ABSOLUTE "${_rel_path}")
        set(_modos_inc_file "${_rel_path}")
    else()
        set(_modos_inc_file "${CMAKE_SOURCE_DIR}/${_rel_path}")
    endif()

    if(NOT EXISTS "${_modos_inc_file}")
        message(FATAL_ERROR "modos_include: configuration file not found: '${_modos_inc_file}'")
    endif()

    include("${_modos_inc_file}")
    unset(_modos_inc_file)
endmacro()

# Internal argument parser for modos_add_module (keeps macro namespace clean).
function(_modos_parse_add_module_args out_path out_layer out_mode out_is_dir)
    cmake_parse_arguments(ADD "STATIC;DYNAMIC" "LAYER" "" ${ARGN})

    list(LENGTH ADD_UNPARSED_ARGUMENTS _nargs)
    if(NOT _nargs EQUAL 1)
        message(FATAL_ERROR
            "modos_add_module: expected exactly one <path> argument (got '${ADD_UNPARSED_ARGUMENTS}').")
    endif()
    list(GET ADD_UNPARSED_ARGUMENTS 0 _raw_path)

    if(ADD_STATIC AND ADD_DYNAMIC)
        message(FATAL_ERROR "modos_add_module(${_raw_path}): cannot specify both STATIC and DYNAMIC.")
    elseif(ADD_DYNAMIC)
        set(_mode "DYNAMIC")
    else()
        set(_mode "STATIC")
    endif()

    if(IS_ABSOLUTE "${_raw_path}")
        set(_resolved "${_raw_path}")
    else()
        set(_resolved "${CMAKE_SOURCE_DIR}/${_raw_path}")
    endif()

    if(NOT EXISTS "${_resolved}")
        message(FATAL_ERROR "modos_add_module: path does not exist: '${_resolved}'")
    endif()

    if(IS_DIRECTORY "${_resolved}")
        set(_is_dir TRUE)
        if(NOT DEFINED ADD_LAYER)
            set(ADD_LAYER "")
        endif()
    else()
        set(_is_dir FALSE)
        if(NOT DEFINED ADD_LAYER OR NOT ADD_LAYER MATCHES "^[0-4]$")
            message(FATAL_ERROR
                "modos_add_module(${_raw_path}): single-file modules require LAYER <0..4>.")
        endif()
    endif()

    set(${out_path} "${_resolved}" PARENT_SCOPE)
    set(${out_layer} "${ADD_LAYER}" PARENT_SCOPE)
    set(${out_mode} "${_mode}" PARENT_SCOPE)
    set(${out_is_dir} "${_is_dir}" PARENT_SCOPE)
endfunction()

# -----------------------------------------------------------------------------
# modos_add_module(<path> [LAYER <0..4>] [STATIC|DYNAMIC])
#
# Append-only module registration. Supports both multi-file directories (with
# CMakeLists.txt + optional default.conf) and single source files (.c/.cpp/.rs/.s).
# Loads optional <dir>/default.conf immediately (at default precedence) and
# queues target creation for Phase 2 so all .conf / CLI overrides settle first.
# -----------------------------------------------------------------------------
macro(modos_add_module)
    _modos_parse_add_module_args(_mam_path _mam_layer _mam_mode _mam_is_dir ${ARGN})

    if(_mam_is_dir AND EXISTS "${_mam_path}/default.conf")
        include("${_mam_path}/default.conf")
    endif()

    # Encode pending module entry as "path|layer|mode|is_dir" in a global list.
    set_property(GLOBAL APPEND PROPERTY _MODOS_PENDING_MODULES
        "${_mam_path}|${_mam_layer}|${_mam_mode}|${_mam_is_dir}"
    )

    unset(_mam_path)
    unset(_mam_layer)
    unset(_mam_mode)
    unset(_mam_is_dir)
endmacro()

# Convenience .conf category helpers (avoid raw LAYER <N> STATIC arguments).
macro(modos_add_arch _path)
    modos_add_module("${_path}" LAYER 0 STATIC)
endmacro()

macro(modos_add_soc _path)
    modos_add_module("${_path}" LAYER 0 STATIC)
endmacro()

macro(modos_add_board _path)
    modos_add_module("${_path}" LAYER 0 STATIC)
endmacro()

macro(modos_add_runtime _path)
    modos_add_module("${_path}" LAYER 0 STATIC)
endmacro()

macro(modos_add_hal _path)
    modos_add_module("${_path}" LAYER 1 STATIC)
endmacro()

macro(modos_add_kernel _path)
    if("${ARGN}" STREQUAL "")
        modos_add_module("${_path}" LAYER 2 STATIC)
    else()
        modos_add_module("${_path}" LAYER 2 ${ARGN})
    endif()
endmacro()

macro(modos_add_static_driver _path)
    modos_add_module("${_path}" LAYER 3 STATIC)
endmacro()

macro(modos_add_dynamic_driver _path)
    modos_add_module("${_path}" LAYER 3 DYNAMIC)
endmacro()

macro(modos_add_static_app _path)
    modos_add_module("${_path}" LAYER 4 STATIC)
endmacro()

macro(modos_add_dynamic_app _path)
    modos_add_module("${_path}" LAYER 4 DYNAMIC)
endmacro()

# -----------------------------------------------------------------------------
# Phase 1: modos_load_config()
#
# Snapshots CLI -D overrides, applies safe opt-in defaults, loads -DMOD_CONFIG
# (defaulting to configs/lm3s6965_rtos.conf), and restores CLI -D precedence.
# -----------------------------------------------------------------------------
macro(modos_load_config)
    # 1. Snapshot user-supplied CLI -D cache overrides before setting defaults.
    set(_MODOS_CLI_OVERRIDES "")
    get_cmake_property(_modos_cache_vars CACHE_VARIABLES)
    foreach(_cv IN LISTS _modos_cache_vars)
        if(_cv MATCHES "^(MOD_|CONFIG_|ARCH_HAS_|SOC_HAS_|CPU_FLAGS|MODOS_RUST_TARGET)"
           AND NOT _cv STREQUAL "MOD_CONFIG")
            list(APPEND _MODOS_CLI_OVERRIDES "${_cv}")
            set("_MODOS_CLI_VAL_${_cv}" "$CACHE{${_cv}}")
        endif()
    endforeach()
    unset(_modos_cache_vars)

    # 2. Safe opt-in defaults (disabled until explicitly enabled by .conf or CLI).
    modos_set_default(MOD_KERNEL "none")
    modos_set_default(CONFIG_ENABLE_LOADER OFF)
    modos_set_default(CONFIG_TICKLESS_IDLE OFF)
    modos_set_default(CONFIG_USERSPACE OFF)
    modos_set_default(CONFIG_64BIT_TICKS OFF)
    modos_set_default(CONFIG_ENABLE_MPU OFF)
    modos_set_default(CONFIG_ENABLE_MMU OFF)
    modos_set_default(CONFIG_TICK_HZ 100)
    modos_set_default(CONFIG_MAX_TASKS 8)
    modos_set_default(CONFIG_TASK_STACK_SIZE 1024)
    modos_set_default(CONFIG_IDLE_STACK_SIZE 256)
    modos_set_default(CONFIG_UART_IRQ_SAFE ON)

    # 3. Resolve MOD_CONFIG (defaulting to configs/lm3s6965_rtos.conf if unset).
    if(NOT DEFINED MOD_CONFIG OR "${MOD_CONFIG}" STREQUAL "")
        set(MOD_CONFIG "configs/lm3s6965_rtos.conf" CACHE STRING "Master modOS .conf file")
    endif()

    if(IS_ABSOLUTE "${MOD_CONFIG}")
        set(_MODOS_CONFIG_FILE "${MOD_CONFIG}")
    elseif(EXISTS "${CMAKE_SOURCE_DIR}/${MOD_CONFIG}")
        set(_MODOS_CONFIG_FILE "${CMAKE_SOURCE_DIR}/${MOD_CONFIG}")
    elseif(EXISTS "${CMAKE_BINARY_DIR}/${MOD_CONFIG}")
        get_filename_component(_MODOS_CONFIG_FILE "${CMAKE_BINARY_DIR}/${MOD_CONFIG}" ABSOLUTE)
    else()
        message(FATAL_ERROR
            "MOD_CONFIG file not found: '${MOD_CONFIG}' "
            "(checked '${CMAKE_SOURCE_DIR}/${MOD_CONFIG}' and '${CMAKE_BINARY_DIR}/${MOD_CONFIG}').")
    endif()

    message(STATUS "modOS: Loading configuration '${_MODOS_CONFIG_FILE}'")
    include("${_MODOS_CONFIG_FILE}")

    # 4. Re-apply snapshotted CLI -D overrides so CLI always beats .conf values.
    foreach(_cv IN LISTS _MODOS_CLI_OVERRIDES)
        set("${_cv}" "${_MODOS_CLI_VAL_${_cv}}")
    endforeach()
endmacro()

# -----------------------------------------------------------------------------
# Format a CMake value as a clean C preprocessor #define value for autoconf.
# -----------------------------------------------------------------------------
function(_modos_format_c_value raw_val out_val)
    string(TOUPPER "${raw_val}" _upper)
    if(_upper STREQUAL "ON" OR _upper STREQUAL "TRUE" OR _upper STREQUAL "YES")
        set(${out_val} "1" PARENT_SCOPE)
    elseif(_upper STREQUAL "OFF" OR _upper STREQUAL "FALSE" OR _upper STREQUAL "NO" OR "${raw_val}" STREQUAL "")
        set(${out_val} "0" PARENT_SCOPE)
    elseif(raw_val MATCHES "^(0x[0-9A-Fa-f]+|[0-9]+)$")
        set(${out_val} "${raw_val}" PARENT_SCOPE)
    else()
        set(${out_val} "\"${raw_val}\"" PARENT_SCOPE)
    endif()
endfunction()

# -----------------------------------------------------------------------------
# Emit ${CMAKE_BINARY_DIR}/modos_inc/modos_autoconf.h
#
# Writes #define macros for all CONFIG_*, ARCH_HAS_*, SOC_HAS_*, and active
# MOD_MODULE_* symbols. Uses configure_file(... COPYONLY) via a staging file
# so timestamps stay unchanged when identical configurations re-run.
# -----------------------------------------------------------------------------
function(modos_emit_autoconf_header)
    set(_inc_root "${CMAKE_BINARY_DIR}/modos_inc")
    set(_out_file "${_inc_root}/modos_autoconf.h")
    set(_tmp_file "${_inc_root}/modos_autoconf.h.tmp")

    get_cmake_property(_all_vars VARIABLES)
    set(_config_vars "")
    set(_arch_cap_vars "")
    set(_soc_cap_vars "")

    foreach(_v IN LISTS _all_vars)
        if(_v MATCHES "^CONFIG_[A-Z0-9_]+$")
            list(APPEND _config_vars "${_v}")
        elseif(_v MATCHES "^ARCH_HAS_[A-Z0-9_]+$")
            list(APPEND _arch_cap_vars "${_v}")
        elseif(_v MATCHES "^SOC_HAS_[A-Z0-9_]+$")
            list(APPEND _soc_cap_vars "${_v}")
        endif()
    endforeach()

    list(REMOVE_DUPLICATES _config_vars)
    list(SORT _config_vars)
    list(REMOVE_DUPLICATES _arch_cap_vars)
    list(SORT _arch_cap_vars)
    list(REMOVE_DUPLICATES _soc_cap_vars)
    list(SORT _soc_cap_vars)

    get_property(_active_mods GLOBAL PROPERTY MODOS_ACTIVE_MODULES)
    if(_active_mods)
        list(REMOVE_DUPLICATES _active_mods)
        list(SORT _active_mods)
    endif()

    set(_hdr "/*\n")
    string(APPEND _hdr " * Auto-generated by modOS CMake configuration engine (cmake/modos_config.cmake).\n")
    string(APPEND _hdr " * DO NOT EDIT MANUALLY — regenerate via cmake -DMOD_CONFIG=...\n")
    string(APPEND _hdr " */\n")
    string(APPEND _hdr "#ifndef MODOS_AUTOCONF_H\n")
    string(APPEND _hdr "#define MODOS_AUTOCONF_H\n\n")

    # Kernel execution tier marker
    string(TOUPPER "${MOD_KERNEL}" _kern_upper)
    string(APPEND _hdr "/* Execution Tier (MOD_KERNEL=${MOD_KERNEL}) */\n")
    string(APPEND _hdr "#define MOD_KERNEL_${_kern_upper} 1\n\n")

    # Active modules
    set(_has_alloc 0)
    string(APPEND _hdr "/* Active Modules (Layers 0..4) */\n")
    foreach(_m IN LISTS _active_mods)
        string(APPEND _hdr "#define MOD_MODULE_${_m} 1\n")
        if(_m MATCHES "^ALLOC($|_)")
            set(_has_alloc 1)
        endif()
    endforeach()
    string(APPEND _hdr "#define MOD_HAS_ALLOC ${_has_alloc}\n\n")

    # Architecture & SoC capability flags
    string(APPEND _hdr "/* Architecture & SoC Capabilities */\n")
    foreach(_v IN LISTS _arch_cap_vars)
        _modos_format_c_value("${${_v}}" _cval)
        string(APPEND _hdr "#define ${_v} ${_cval}\n")
    endforeach()
    foreach(_v IN LISTS _soc_cap_vars)
        _modos_format_c_value("${${_v}}" _cval)
        string(APPEND _hdr "#define ${_v} ${_cval}\n")
    endforeach()
    string(APPEND _hdr "\n")

    # Kernel configuration parameters
    string(APPEND _hdr "/* Configuration Parameters (CONFIG_*) */\n")
    foreach(_v IN LISTS _config_vars)
        _modos_format_c_value("${${_v}}" _cval)
        string(APPEND _hdr "#define ${_v} ${_cval}\n")
    endforeach()
    string(APPEND _hdr "\n#endif /* MODOS_AUTOCONF_H */\n")

    file(MAKE_DIRECTORY "${_inc_root}")
    file(WRITE "${_tmp_file}" "${_hdr}")
    configure_file("${_tmp_file}" "${_out_file}" COPYONLY)
    file(REMOVE "${_tmp_file}")

    message(STATUS "modOS: Emitted '${_out_file}'")
endfunction()

# -----------------------------------------------------------------------------
# Configure-Time Dependency, Capability & Privilege Validation Guards
# -----------------------------------------------------------------------------
function(modos_validate_config)
    # 1. Valid execution tier & Layer 2 kernel-mode consistency
    if(NOT (MOD_KERNEL STREQUAL "rtos"
            OR MOD_KERNEL STREQUAL "baremetal"
            OR MOD_KERNEL STREQUAL "none"))
        message(FATAL_ERROR
            "Invalid MOD_KERNEL='${MOD_KERNEL}'. Must be 'rtos', 'baremetal', or 'none'.")
    endif()

    get_property(_layer2_mods GLOBAL PROPERTY MODOS_LAYER2_MODULES)
    if(MOD_KERNEL STREQUAL "none" AND _layer2_mods)
        message(FATAL_ERROR
            "Invalid configuration: MOD_KERNEL='none' cannot be combined with Layer 2 kernel "
            "modules (${_layer2_mods}). Set MOD_KERNEL='baremetal' or 'rtos', or remove the Layer 2 modules.")
    endif()

    # 2. Mandatory Layer 0 irreducible boot chain
    get_property(_has_arch    GLOBAL PROPERTY MODOS_HAS_ARCH)
    get_property(_has_soc     GLOBAL PROPERTY MODOS_HAS_SOC)
    get_property(_has_board   GLOBAL PROPERTY MODOS_HAS_BOARD)
    get_property(_has_runtime GLOBAL PROPERTY MODOS_HAS_RUNTIME)
    get_property(_ld_script   GLOBAL PROPERTY MODOS_LINKER_SCRIPT)
    get_property(_board_cfg   GLOBAL PROPERTY MODOS_BOARD_CONFIG_H)

    if(NOT _has_arch OR NOT _has_soc OR NOT _has_board OR NOT _has_runtime)
        message(FATAL_ERROR
            "Incomplete Layer 0 boot chain: arch=${_has_arch}, soc=${_has_soc}, "
            "board=${_has_board}, runtime=${_has_runtime}. All four Layer 0 modules are mandatory.")
    endif()
    if(NOT _ld_script OR NOT EXISTS "${_ld_script}")
        message(FATAL_ERROR "Board module must provide an existing LINKER_SCRIPT (got '${_ld_script}').")
    endif()
    if(NOT _board_cfg OR NOT EXISTS "${_board_cfg}")
        message(FATAL_ERROR "Board module must provide an existing BOARD_CONFIG_H (got '${_board_cfg}').")
    endif()

    # 3. MPU/MMU mutual exclusion and hardware capability checks
    if(CONFIG_ENABLE_MPU AND CONFIG_ENABLE_MMU)
        message(FATAL_ERROR
            "Invalid configuration: CONFIG_ENABLE_MPU and CONFIG_ENABLE_MMU are mutually exclusive.")
    endif()
    if(CONFIG_ENABLE_MPU AND NOT ARCH_HAS_MPU)
        message(FATAL_ERROR
            "Invalid configuration: CONFIG_ENABLE_MPU=ON requires ARCH_HAS_MPU=1.")
    endif()
    if(CONFIG_ENABLE_MMU AND NOT ARCH_HAS_MMU)
        message(FATAL_ERROR
            "Invalid configuration: CONFIG_ENABLE_MMU=ON requires ARCH_HAS_MMU=1.")
    endif()

    # 4. Privilege isolation guard (CONFIG_USERSPACE)
    if(CONFIG_USERSPACE)
        if(MOD_KERNEL STREQUAL "none")
            message(FATAL_ERROR
                "Invalid configuration: CONFIG_USERSPACE=ON cannot be used with MOD_KERNEL=none.")
        endif()
        if(NOT (ARCH_HAS_MPU OR ARCH_HAS_MMU))
            message(FATAL_ERROR
                "Invalid configuration: CONFIG_USERSPACE=ON requires hardware MPU or MMU support.")
        endif()
        if(NOT (CONFIG_ENABLE_MPU OR CONFIG_ENABLE_MMU))
            message(FATAL_ERROR
                "Invalid configuration: CONFIG_USERSPACE=ON requires an active memory management module "
                "(CONFIG_ENABLE_MPU=ON or CONFIG_ENABLE_MMU=ON).")
        endif()
    endif()

    # 4b. Stack sizing and task count sanity guards
    if(CONFIG_MAX_TASKS LESS 2)
        message(FATAL_ERROR
            "Invalid configuration: CONFIG_MAX_TASKS must be >= 2 (got ${CONFIG_MAX_TASKS}).")
    endif()
    math(EXPR _stack_pow2_check "${CONFIG_TASK_STACK_SIZE} & (${CONFIG_TASK_STACK_SIZE} - 1)")
    if(CONFIG_TASK_STACK_SIZE LESS_EQUAL 0 OR NOT _stack_pow2_check EQUAL 0)
        message(FATAL_ERROR
            "Invalid configuration: CONFIG_TASK_STACK_SIZE must be a positive power of 2 (got ${CONFIG_TASK_STACK_SIZE}).")
    endif()

    # 5. Dynamic module guards
    get_property(_dyn_targets GLOBAL PROPERTY MODOS_DYNAMIC_TARGETS)
    if(_dyn_targets)
        if(NOT CONFIG_ENABLE_LOADER)
            message(FATAL_ERROR
                "Invalid configuration: DYNAMIC modules (${_dyn_targets}) require CONFIG_ENABLE_LOADER=ON.")
        endif()
        if(MOD_KERNEL STREQUAL "none")
            message(FATAL_ERROR
                "Invalid configuration: DYNAMIC modules (${_dyn_targets}) cannot be used with MOD_KERNEL=none.")
        endif()
    endif()

    # 6. Scheduler <-> MOD_KERNEL pairing
    get_property(_active_mods GLOBAL PROPERTY MODOS_ACTIVE_MODULES)
    set(_has_sched FALSE)
    foreach(_m IN LISTS _active_mods)
        if(_m MATCHES "^SCHED_")
            set(_has_sched TRUE)
        endif()
    endforeach()
    if(MOD_KERNEL STREQUAL "rtos" AND NOT _has_sched)
        message(FATAL_ERROR
            "Invalid configuration: MOD_KERNEL=rtos requires at least one scheduler module (e.g., sched_rr).")
    endif()
    if(NOT MOD_KERNEL STREQUAL "rtos" AND _has_sched)
        message(FATAL_ERROR
            "Invalid configuration: scheduler modules require MOD_KERNEL=rtos (got MOD_KERNEL='${MOD_KERNEL}').")
    endif()

    # 7. Application or Loader requirement
    get_property(_layer4_mods GLOBAL PROPERTY MODOS_LAYER4_MODULES)
    if(NOT _layer4_mods AND NOT CONFIG_ENABLE_LOADER)
        message(FATAL_ERROR
            "Invalid configuration: no Layer 4 application registered and CONFIG_ENABLE_LOADER is OFF.")
    endif()
endfunction()

# -----------------------------------------------------------------------------
# Stage Private _passthru/ Symlinks for Omitted HAL/Kernel Modules
#
# Allows include/hal/*.h (and include/kernel/public/io.h when MOD_KERNEL=none
# and CONFIG_USERSPACE=OFF) to inline Layer 0 primitives cleanly while keeping
# arch/, soc/, and boards/ out of upper-layer -I search paths. Never exposes
# _passthru/ in layer4 when CONFIG_USERSPACE=ON.
# -----------------------------------------------------------------------------
function(modos_stage_passthru_headers)
    set(_inc_root "${CMAKE_BINARY_DIR}/modos_inc")
    foreach(_lvl IN ITEMS 1 2 3 4)
        file(REMOVE_RECURSE "${_inc_root}/layer${_lvl}/_passthru")
    endforeach()

    get_property(_active_mods GLOBAL PROPERTY MODOS_ACTIVE_MODULES)
    get_property(_arch_dir  GLOBAL PROPERTY MODOS_ARCH_INC_DIR)
    get_property(_soc_dir   GLOBAL PROPERTY MODOS_SOC_INC_DIR)
    get_property(_board_dir GLOBAL PROPERTY MODOS_BOARD_INC_DIR)

    list(FIND _active_mods "HAL"      _idx_hal_all)
    list(FIND _active_mods "HAL_CPU"  _idx_hal_cpu)
    list(FIND _active_mods "HAL_MEM"  _idx_hal_mem)
    list(FIND _active_mods "HAL_UART" _idx_hal_uart)

    set(_need_cpu_pt FALSE)
    set(_need_mem_pt FALSE)
    set(_need_uart_pt FALSE)
    if(_idx_hal_all EQUAL -1)
        if(_idx_hal_cpu EQUAL -1)
            set(_need_cpu_pt TRUE)
        endif()
        if(_idx_hal_mem EQUAL -1)
            set(_need_mem_pt TRUE)
        endif()
        if(_idx_hal_uart EQUAL -1)
            set(_need_uart_pt TRUE)
        endif()
    endif()

    # Layers 1..3 get _passthru/ links ONLY for omitted HAL units.
    foreach(_lvl IN ITEMS 1 2 3)
        set(_pt "${_inc_root}/layer${_lvl}/_passthru")
        if(_need_cpu_pt OR _need_mem_pt)
            file(MAKE_DIRECTORY "${_pt}")
            file(CREATE_LINK "${_arch_dir}" "${_pt}/arch" SYMBOLIC)
        endif()
        if(_need_cpu_pt)
            file(MAKE_DIRECTORY "${_pt}")
            file(CREATE_LINK "${_board_dir}" "${_pt}/board" SYMBOLIC)
        endif()
        if(_need_uart_pt)
            file(MAKE_DIRECTORY "${_pt}")
            file(CREATE_LINK "${_soc_dir}" "${_pt}/soc" SYMBOLIC)
        endif()
    endforeach()

    # Layer 4 gets _passthru/ ONLY when the io module is omitted AND CONFIG_USERSPACE=OFF.
    list(FIND _active_mods "IO" _idx_mod_io)
    if(_idx_mod_io EQUAL -1 AND NOT CONFIG_USERSPACE)
        set(_pt4 "${_inc_root}/layer4/_passthru")
        file(MAKE_DIRECTORY "${_pt4}")
        file(CREATE_LINK "${CMAKE_SOURCE_DIR}/include/hal" "${_pt4}/hal" SYMBOLIC)
        if(_need_cpu_pt OR _need_mem_pt)
            file(CREATE_LINK "${_arch_dir}" "${_pt4}/arch" SYMBOLIC)
        endif()
        if(_need_cpu_pt)
            file(CREATE_LINK "${_board_dir}" "${_pt4}/board" SYMBOLIC)
        endif()
        if(_need_uart_pt)
            file(CREATE_LINK "${_soc_dir}" "${_pt4}/soc" SYMBOLIC)
        endif()
    endif()
endfunction()

# -----------------------------------------------------------------------------
# Phase 2: modos_finalize_config()
#
# Materializes all queued modules with their designated link modes, validates
# all dependency/privilege guards, stages _passthru/ links for omitted units,
# and emits modos_autoconf.h.
# -----------------------------------------------------------------------------
function(modos_finalize_config)
    modos_init_layer_staging()

    get_property(_pending GLOBAL PROPERTY _MODOS_PENDING_MODULES)
    set(_mod_idx 0)

    foreach(_entry IN LISTS _pending)
        string(REPLACE "|" ";" _parts "${_entry}")
        list(GET _parts 0 _m_path)
        list(GET _parts 1 _m_layer)
        list(GET _parts 2 _m_mode)
        list(GET _parts 3 _m_is_dir)

        set(_MODOS_CURRENT_LINK_MODE "${_m_mode}")

        if(_m_is_dir)
            get_filename_component(_m_stem "${_m_path}" NAME)
            string(REGEX REPLACE "[^A-Za-z0-9_]" "_" _m_safe "${_m_stem}")
            set(_m_bin_dir "${CMAKE_BINARY_DIR}/modos_modules/${_mod_idx}_${_m_safe}")
            add_subdirectory("${_m_path}" "${_m_bin_dir}")
        else()
            get_filename_component(_m_stem "${_m_path}" NAME_WE)
            if(_m_layer GREATER_EQUAL 3)
                set(_m_allow_dyn TRUE)
            else()
                set(_m_allow_dyn FALSE)
            endif()
            modos_define_module(
                NAME "${_m_stem}"
                LAYER "${_m_layer}"
                ALLOW_DYNAMIC "${_m_allow_dyn}"
                SOURCES "${_m_path}"
            )
        endif()

        math(EXPR _mod_idx "${_mod_idx} + 1")
    endforeach()

    modos_validate_config()
    modos_stage_passthru_headers()
    modos_emit_autoconf_header()
endfunction()
