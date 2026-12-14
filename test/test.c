#include <stdio.h>
#include <FreeRTOS.h>
#include <pico/stdlib.h>
#include <stdint.h>
#include <semphr.h>
#include <task.h>
#include "../include/semaphore_test.h"
#include "../include/deadlock.h"

#include <unity.h>
#include "unity_config.h"

#include "../include/orphan.h"


static SemaphoreHandle_t sem;
static int counter;

static SemaphoreHandle_t lock_a, lock_b;
static TaskHandle_t task1, task2;
static deadlock_args_t args1, args2;
static volatile int completed;

static TaskHandle_t orphan_task;
static orphan_args_t orphan_args;
static volatile int orphan_counter;


void setUp(void) {
    sem = xSemaphoreCreateCounting(1, 1);
    counter = 0;

    orphan_counter = 0;
}

void tearDown(void) {
    if (orphan_task)
    {
        vTaskDelete(orphan_task);
        orphan_task = NULL;
    }

    if (task1)  { vTaskDelete(task1);         task1 = NULL;   }
    if (task2)  { vTaskDelete(task2);         task2 = NULL;   }
    if (lock_a) { vSemaphoreDelete(lock_a);   lock_a = NULL;  }
    if (lock_b) { vSemaphoreDelete(lock_b);   lock_b = NULL;  }
    vSemaphoreDelete(sem);
}

/* Lock available: acquires, increments, releases */
void test_lock_available_increments(void) {
    TEST_ASSERT_EQUAL(pdTRUE, semaphore_loop(sem, &counter, "test", 0));
    TEST_ASSERT_EQUAL_INT(1, counter);
    TEST_ASSERT_EQUAL(1, uxSemaphoreGetCount(sem));   /* given back */
}

/* Lock held: times out, no side effect, lock untouched */
void test_lock_held_times_out(void) {
    TEST_ASSERT_EQUAL(pdTRUE, xSemaphoreTake(sem,0));   /* hold the lock first */
    TEST_ASSERT_EQUAL(pdFALSE, semaphore_loop(sem, &counter, "test", 10));
    TEST_ASSERT_EQUAL_INT(0, counter);
    TEST_ASSERT_EQUAL(0, uxSemaphoreGetCount(sem));   /* still held */
    xSemaphoreGive(sem);
}

/* Repeated calls each release the lock, so all increments land */
void test_repeated_calls(void) {
    for (int i = 0; i < 5; i++)
    {
        TEST_ASSERT_EQUAL(pdTRUE, semaphore_loop(sem, &counter, "test", 0));
    }
    TEST_ASSERT_EQUAL_INT(5, counter);
}

void test_two_deadlock(void)
{
    lock_a = xSemaphoreCreateCounting(1, 1);
    lock_b = xSemaphoreCreateCounting(1, 1);
    completed = 0;
    args1 = (deadlock_args_t){ lock_a, lock_b, &completed };
    args2 = (deadlock_args_t){ lock_b, lock_a, &completed };

    BaseType_t r1 = xTaskCreate(deadlock_thread, "T1", configMINIMAL_STACK_SIZE,
                                &args1, tskIDLE_PRIORITY + 1, &task1);
    BaseType_t r2 = xTaskCreate(deadlock_thread, "T2", configMINIMAL_STACK_SIZE,
                                &args2, tskIDLE_PRIORITY + 1, &task2);
    TEST_ASSERT_EQUAL(pdPASS, r1);
    TEST_ASSERT_EQUAL(pdPASS, r2);

    vTaskDelay(pdMS_TO_TICKS(200));      /* give them time to get stuck */

    /* check while they're still blocked: both are waiting on a lock */
    TEST_ASSERT_EQUAL(eBlocked, eTaskGetState(task1));
    TEST_ASSERT_EQUAL(eBlocked, eTaskGetState(task2));

    /* freeze them, then look at the shared state */
    vTaskSuspend(task1);
    vTaskSuspend(task2);
    TEST_ASSERT_EQUAL(0, uxSemaphoreGetCount(lock_a));   /* both locks are held */
    TEST_ASSERT_EQUAL(0, uxSemaphoreGetCount(lock_b));
    TEST_ASSERT_EQUAL_INT(0, completed);                 /* nobody got both locks */
}

/*
==============================
====== Activity 5 Tests ======
==============================
*/

static void start_thread(TaskFunction_t fn) {
    orphan_args = (orphan_args_t){ sem, &orphan_counter };
    BaseType_t r = xTaskCreate(fn, "Worker", configMINIMAL_STACK_SIZE * 4,   // these call printf
                               &orphan_args, tskIDLE_PRIORITY + 1, &orphan_task);
    TEST_ASSERT_EQUAL(pdPASS, r);
}

// Functionality: an even count prints and releases the lock
void test_orphaned_step_releases_on_even(void) {
    orphan_counter = 1;                       // next increment makes it even
    TEST_ASSERT_EQUAL(pdTRUE, orphaned_lock_step(sem, &orphan_counter, 0));
    TEST_ASSERT_EQUAL_INT(2, orphan_counter);
    TEST_ASSERT_EQUAL(1, uxSemaphoreGetCount(sem));
}

// The bug at function level: an odd count keeps the lock, so the next pass can't get it */
void test_orphaned_step_keeps_lock_on_odd(void) {
    TEST_ASSERT_EQUAL(pdTRUE, orphaned_lock_step(sem, &orphan_counter, 0));
    TEST_ASSERT_EQUAL_INT(1, orphan_counter);
    TEST_ASSERT_EQUAL(0, uxSemaphoreGetCount(sem));            // orphaned
    TEST_ASSERT_EQUAL(pdFALSE, orphaned_lock_step(sem, &orphan_counter, 10));
    TEST_ASSERT_EQUAL_INT(1, orphan_counter);
}

// The bug at thread level: it stops after one pass and never lets go
void test_orphaned_thread_deadlocks(void) {
    start_thread(orphaned_lock_thread);
    vTaskDelay(pdMS_TO_TICKS(200));
    TEST_ASSERT_EQUAL(eBlocked, eTaskGetState(orphan_task));
    vTaskSuspend(orphan_task);
    TEST_ASSERT_EQUAL_INT(1, orphan_counter);                  // never reached 2
    TEST_ASSERT_EQUAL(0, uxSemaphoreGetCount(sem));            // lock still held
}

// Fixed version releases on both the odd and the even path
void test_fixed_step_always_releases(void) {
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_EQUAL(pdTRUE, fixed_lock_step(sem, &orphan_counter, 0));
        TEST_ASSERT_EQUAL(1, uxSemaphoreGetCount(sem));
    }
    TEST_ASSERT_EQUAL_INT(4, orphan_counter);
}

// Fixed thread keeps counting and the lock stays available
void test_fixed_thread_makes_progress(void) {
    start_thread(fixed_lock_thread);
    vTaskDelay(pdMS_TO_TICKS(100));
    int first = orphan_counter;
    vTaskDelay(pdMS_TO_TICKS(100));
    int second = orphan_counter;
    TEST_ASSERT_GREATER_THAN_INT(first, second);               // second > first
    TEST_ASSERT_EQUAL(pdTRUE, xSemaphoreTake(sem, pdMS_TO_TICKS(100)));
    xSemaphoreGive(sem);
}





static void runner(void *p) {
    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(5000));
        UNITY_BEGIN();
        RUN_TEST(test_lock_available_increments);
        RUN_TEST(test_lock_held_times_out);
        RUN_TEST(test_repeated_calls);
        RUN_TEST(test_two_deadlock);

        // Activity 5 Tests
        RUN_TEST(test_orphaned_step_releases_on_even);
        RUN_TEST(test_orphaned_step_keeps_lock_on_odd);
        RUN_TEST(test_orphaned_thread_deadlocks);
        RUN_TEST(test_fixed_step_always_releases);
        RUN_TEST(test_fixed_thread_makes_progress);


        vTaskDelay(pdMS_TO_TICKS(5000));
        UNITY_END();
    }
}

int main(void) {
    stdio_init_all();
    xTaskCreate(runner, "Runner", configMINIMAL_STACK_SIZE * 4,
                NULL, tskIDLE_PRIORITY + 1, NULL);
    vTaskStartScheduler();
    return 0;
}