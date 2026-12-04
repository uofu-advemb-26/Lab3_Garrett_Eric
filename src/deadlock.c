
#include "deadlock.h"
#include <task.h>

void deadlock_thread(void *pvParameters)
{
    deadlock_args_t *args = pvParameters;

    while (1)
    {
        xSemaphoreTake(args->first, portMAX_DELAY);
        vTaskDelay(pdMS_TO_TICKS(10));
        xSemaphoreTake(args->second, portMAX_DELAY);
        {
            (*args->completed)++;
        }
        xSemaphoreGive(args->second);
        xSemaphoreGive(args->first);
    }
}