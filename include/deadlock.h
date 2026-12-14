
#pragma once
#include <FreeRTOS.h>
#include <semphr.h>

typedef struct {
    SemaphoreHandle_t first;
    SemaphoreHandle_t second;
    volatile int *completed;
} deadlock_args_t;

void deadlock_thread(void *pvParameters);
