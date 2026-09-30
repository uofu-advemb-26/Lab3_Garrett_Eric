#pragma once
#include <FreeRTOS.h>
#include <semphr.h>

BaseType_t semaphore_loop(SemaphoreHandle_t sem, int *counter,
                   const char *src, TickType_t timeout);