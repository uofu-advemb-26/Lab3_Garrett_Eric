
#pragma once
#include <FreeRTOS.h>
#include <semphr.h>

typedef struct {
    SemaphoreHandle_t sem;
    volatile int *counter;
} orphan_args_t;

BaseType_t orphaned_lock_step(SemaphoreHandle_t sem, volatile int *counter, TickType_t timeout);
BaseType_t fixed_lock_step(SemaphoreHandle_t sem, volatile int *counter, TickType_t timeout);

void orphaned_lock_thread(void *pvParameters);
void fixed_lock_thread(void *pvParameters);