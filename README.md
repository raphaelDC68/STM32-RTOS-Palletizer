# Real-Time OS: Automated Palletizer System

## Context
Industrial automation requires precise, deterministic, and highly concurrent software architectures. This project involved entirely automating a multi-stage palletizer system within the Factory I/O simulation environment. 

The core technical challenge was developing robust C software on an **STM32F072RB Nucleo board** running **FreeRTOS**, managing multiple asynchronous mechanical stages — carton distribution, clamping, and an elevator mechanism — without blocking the CPU.

## Real-Time Architecture & Concurrency
The system was divided into five distinct concurrent FreeRTOS tasks to separate mechanical logic from hardware I/O:

* **Sequential Logic Tasks:** Three interconnected tasks (`vTask1`, `vTask2`, `vTask3`) managed the physical assembly line. Strict synchronization was achieved using Binary Semaphores (e.g., `xSem_arrive_carton`, `xSem_etage1`) to safely orchestrate the hand-offs between carton accumulation, door pushing, and elevator movement.
* **Pub/Sub Sensor Pattern:** Instead of inefficient active polling, I implemented a Publisher/Subscriber model. A dedicated, high-priority `Task_Pub` continuously monitors a 32-bit sensor state array. Logic tasks subscribe to specific sensor states via a FreeRTOS Message Queue (`xSubscribeQueue`), and the publisher unblocks them using semaphores the exact moment their awaited physical event occurs.

## Hardware-Level Optimization (STM32 DMA)
To maximize CPU efficiency, communication with the actuators and sensors was offloaded to the microcontroller's **Direct Memory Access (DMA)** controller over USART. 

* **Interrupt-Driven Actuation:** The `Task_Write` safely packages actuation commands and initiates a DMA transfer. The task is immediately suspended, relinquishing CPU time, until an Interrupt Service Routine (ISR) signals a Transfer Complete (`TCIF4`) flag, triggering a context switch to resume the task.
* **Resource Protection:** A FreeRTOS Mutex (`xConsoleMutex`) was deployed to strictly protect the shared DMA transmission buffers from race conditions caused by simultaneous actuator requests from different logic tasks.

## Pub/Sub Implementation Snippet
Below is a snippet showcasing the robust subscription mechanism. Tasks send their physical requirements to a queue, allowing them to wait efficiently (yielding the CPU) until the exact sensor state is validated by the publisher task.

```c
// --- SUBSCRIPTION MECHANISM (Logic Task) ---
// Wait for a specific carton limit sensor to trigger (state = 0)
message.psem = &xSem2;         // Semaphore to be signaled
message.sensor_id = 4;         // Pusher limit sensor ID
message.sensor_state = 0;      // Target physical state

pm = &message;
// Send subscription to the publisher queue
xQueueSendToBack(xSubscribeQueue, &pm, 1);

// Yield CPU and wait indefinitely until the Publisher signals the semaphore
xSemaphoreTake(xSem2, portMAX_DELAY);


// --- PUBLISHER MECHANISM (Task_Pub) ---
// Check registered subscriptions against real-time DMA sensor readings
for (int i = 0; i < TAB_SUSCRIBE_SIZE; i++) 
{
    if(sub_tab[i].psem != NULL && sensor[sub_tab[i].sensor_id] == sub_tab[i].sensor_state) 
    {
        // Signal the semaphore to wake up the subscription task
        xSemaphoreGive(*(sub_tab[i].psem));
        
        // Clear registry
        sub_tab[i].psem = NULL;
        sub_tab[i].sensor_id = 0;
        sub_tab[i].sensor_state = 0;
    }
}
