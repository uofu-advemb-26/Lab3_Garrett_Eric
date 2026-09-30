#include <stdio.h>
#include "semaphore.h"
#include <FreeRTOS.h>
#include <semphr.h>

BaseType_t semaphore_loop(SemaphoreHandle_t sem, int *counter,
                   const char *src, TickType_t timeout)
{
BaseType_t status = xSemaphoreTake(sem, timeout);
    if (status != pdTRUE)
        return status;                 /* didn't get the lock: no side effect */

    (*counter)++;
    printf("hello world from %s! Count %d\n", src, *counter);
    xSemaphoreGive(sem);
    return pdTRUE;
}
