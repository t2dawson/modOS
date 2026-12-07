/*
 * Layer 4 User Application: Dual-Task Round-Robin UART Demo.
 *
 * Layer boundary: Includes ONLY public kernel APIs (kernel/public/io.h and
 * kernel/public/task.h). Registers tasks inside main() and returns; the RTOS
 * boot module subsequently launches the scheduler.
 */
#include "kernel/public/io.h"
#include "kernel/public/task.h"

static volatile unsigned int task1_count = 0U;
static volatile unsigned int task2_count = 0U;

static void task1(void)
{
	for (;;) {
		task1_count++;
		os_puts("Task 1 running\n");
		for (volatile unsigned int delay = 0U; delay < 1000000U; ++delay) {
		}
	}
}

static void task2(void)
{
	for (;;) {
		task2_count++;
		os_puts("Task 2 running\n");
		for (volatile unsigned int delay = 0U; delay < 1000000U; ++delay) {
		}
	}
}

int main(void)
{
	if (os_task_create(task1) < 0 || os_task_create(task2) < 0) {
		os_puts("Failed to create demo tasks\n");
		return -1;
	}

	return 0;
}
