#pragma once
typedef void* SemaphoreHandle_t;
#define portMAX_DELAY 0
#define pdTRUE 1
#define xSemaphoreCreateMutex() ((void*)1)
#define xSemaphoreTake(mutex, ticks) 1
#define xSemaphoreGive(mutex) (void)0
