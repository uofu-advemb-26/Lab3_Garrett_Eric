
#include <stdio.h>
#include "orphan.h"
#include <task.h>

BaseType_t orphaned_lock_step(SemaphoreHandle_t sem, volatile int *counter, TickType_t timeout)
{
    if (xSemaphoreTake(sem, timeout) != pdTRUE)
        return pdFALSE;
    (*counter)++;
    if (*counter % 2) {
        return pdTRUE;          // Possible to exit function before releasing semaphore
    }
    printf("Count %d\n", *counter);
    xSemaphoreGive(sem);
    return pdTRUE;
}

BaseType_t fixed_lock_step(SemaphoreHandle_t sem, volatile int *counter, TickType_t timeout)
{
    if (xSemaphoreTake(sem, timeout) != pdTRUE)
        return pdFALSE;
    {
        (*counter)++;
        if ((*counter % 2) == 0) {
            printf("Count %d\n", *counter);
        }
    }
    xSemaphoreGive(sem);        // Always returns semaphore before returning function
    return pdTRUE;
}

void orphaned_lock_thread(void *pvParameters)
{
    orphan_args_t *a = pvParameters;
    while (1) {
        orphaned_lock_step(a->sem, a->counter, portMAX_DELAY);
    }
}

void fixed_lock_thread(void *pvParameters)
{
    orphan_args_t *a = pvParameters;
    while (1) {
        fixed_lock_step(a->sem, a->counter, portMAX_DELAY);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}