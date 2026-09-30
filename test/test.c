#include <stdio.h>
#include <FreeRTOS.h>
#include <pico/stdlib.h>
#include <stdint.h>
#include <semphr.h>
#include <task.h>

#include <unity.h>
#include "unity_config.h"


static SemaphoreHandle_t sem, done;
static int count;

void setUp(void) {
    sem = xSemaphoreCreateCounting(1, 1);
    count = 0;
}

void tearDown(void) {
    vSemaphoreDelete(sem);
    vSemaphoreDelete(done);
}

/* Lock available: acquires, increments, releases */
void test_lock_available_increments(void) {
    TEST_ASSERT_EQUAL(pdTRUE, do_loop(sem, &counter, "test", 0));
    TEST_ASSERT_EQUAL_INT(1, counter);
    TEST_ASSERT_EQUAL(1, uxSemaphoreGetCount(sem));   /* given back */
}

/* Lock held: times out, no side effect, lock untouched */
void test_lock_held_times_out(void) {
    xSemaphoreTake(sem, 0);
    TEST_ASSERT_EQUAL(pdFALSE, do_loop(sem, &counter, "test", 10));
    TEST_ASSERT_EQUAL_INT(0, counter);
    TEST_ASSERT_EQUAL(0, uxSemaphoreGetCount(sem));   /* still held */
    xSemaphoreGive(sem);
}

/* Repeated calls each release the lock, so all increments land */
void test_repeated_calls(void) {
    for (int i = 0; i < 5; i++)
    TEST_ASSERT_EQUAL(pdTRUE, do_loop(sem, &counter, "test", 0));
    TEST_ASSERT_EQUAL_INT(5, counter);
}

static void runner(void *p) {
    sleep_ms(5000);   /* time to open the serial monitor */
    UNITY_BEGIN();
    RUN_TEST(test_lock_available_increments);
    RUN_TEST(test_lock_held_times_out);
    RUN_TEST(test_repeated_calls);
    UNITY_END();
    for (;;) vTaskDelay(portMAX_DELAY);
}

int main(void) {
    stdio_init_all();
    xTaskCreate(runner, "Runner", configMINIMAL_STACK_SIZE * 4,
                NULL, tskIDLE_PRIORITY + 1, NULL);
    vTaskStartScheduler();
    return 0;
}
