/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "stm32f4xx_hal.h"

/* Private defines -----------------------------------------------------------*/
#define BUTTON_PORT     GPIOA
#define BUTTON_PIN      GPIO_PIN_0
#define LED_PORT        GPIOB
#define LED_PIN         GPIO_PIN_12
#define QUEUE_LENGTH    5
#define ITEM_SIZE       sizeof(uint8_t)

/* Private variables ---------------------------------------------------------*/
static QueueHandle_t xButtonQueue;

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void vTaskReadButton(void *pvParameters);
static void vTaskControlLED(void *pvParameters);

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
    /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
    HAL_Init();

    /* Configure the system clock */
    SystemClock_Config();

    /* Initialize all configured peripherals */
    MX_GPIO_Init();

    /* Create the queue BEFORE creating tasks */
    xButtonQueue = xQueueCreate(QUEUE_LENGTH, ITEM_SIZE);
    configASSERT(xButtonQueue != NULL);

    /* Create Task 1: Read Button (higher priority = more reactive) */
    BaseType_t result1 = xTaskCreate(
        vTaskReadButton,           // Function pointer
        "ButtonTask",              // Task name (debug)
        128,                       // Stack size (words)
        NULL,                      // Parameters
        tskIDLE_PRIORITY + 2,      // Priority (high)
        NULL                       // Task handle
    );
    configASSERT(result1 == pdPASS);

    /* Create Task 2: Control LED (normal priority) */
    BaseType_t result2 = xTaskCreate(
        vTaskControlLED,
        "LEDTask",
        128,
        NULL,
        tskIDLE_PRIORITY + 1,      // Priority (normal)
        NULL
    );
    configASSERT(result2 == pdPASS);

    /* Start the FreeRTOS scheduler (never returns) */
    vTaskStartScheduler();

    /* Should never reach here */
    while (1)
    {
        // Execution error: scheduler failed to start
    }
}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* GPIO Ports Clock Enable */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* Configure LED pin output level (OFF initially) */
    HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_RESET);

    /* Configure BUTTON pin: PA0 (input with pull-up) */
    GPIO_InitStruct.Pin = BUTTON_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(BUTTON_PORT, &GPIO_InitStruct);

    /* Configure LED pin: PB7 (output push-pull) */
    GPIO_InitStruct.Pin = LED_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_PORT, &GPIO_InitStruct);
}

/**
  * @brief  Task that reads button state and sends to queue
  * @param  pvParameters: Not used
  * @retval None
  */
static void vTaskReadButton(void *pvParameters)
{
    (void)pvParameters;  // Avoid unused parameter warning

    uint8_t lastState = 1;  // Initial state: released (pull-up = HIGH)
    uint8_t currentState, confirmedState;

    for (;;)
    {
        /* Read current button state */
        currentState = HAL_GPIO_ReadPin(BUTTON_PORT, BUTTON_PIN);

        /* Detect state change */
        if (currentState != lastState)
        {
            /* Debouncing: wait 50ms for signal to stabilize */
            vTaskDelay(pdMS_TO_TICKS(50));

            /* Re-read to confirm the change (avoid false positives) */
            confirmedState = HAL_GPIO_ReadPin(BUTTON_PORT, BUTTON_PIN);

            /* If state is still different, it's a real change */
            if (confirmedState != lastState)
            {
                /* Send new state to queue (timeout: 100ms) */
                if (xQueueSend(xButtonQueue, &confirmedState, pdMS_TO_TICKS(100)) == pdPASS)
                {
                    /* Message sent successfully */
                    lastState = confirmedState;
                }
                else
                {
                    /* Queue full (rare if QUEUE_LENGTH = 5) */
                    /* Could add error handling here (LED blink, counter, etc.) */
                }
            }
        }

        /* Sampling period: check button every 10ms */
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

/**
  * @brief  Task that receives button state and controls LED
  * @param  pvParameters: Not used
  * @retval None
  */
static void vTaskControlLED(void *pvParameters)
{
    (void)pvParameters;  // Avoid unused parameter warning

    uint8_t receivedState;

    for (;;)
    {
        /* Wait for message from queue (blocking indefinitely) */
        if (xQueueReceive(xButtonQueue, &receivedState, portMAX_DELAY) == pdPASS)
        {
            /* Message received successfully */

            /* Control LED based on button state */
            /* With pull-up: 0 = pressed, 1 = released */
            if (receivedState == 0)
            {
                /* Button pressed -> Turn LED ON */
                HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_SET);
            }
            else
            {
                /* Button released -> Turn LED OFF */
                HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_RESET);
            }
        }
    }
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    /* Configure the main internal regulator output voltage */
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    /* Initializes the RCC Oscillators */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    RCC_OscInitStruct.HSIState = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
    RCC_OscInitStruct.PLL.PLLM = 8;
    RCC_OscInitStruct.PLL.PLLN = 50;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
    RCC_OscInitStruct.PLL.PLLQ = 7;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    /* Initializes the CPU, AHB and APB buses clocks */
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
    {
        Error_Handler();
    }
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
    /* Disable interrupts */
    __disable_irq();

    /* Infinite loop */
    while (1)
    {
        // Stay here for debugging
    }
}

#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
    /* User can add his own implementation to report the file name and line number,
       ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
}
#endif /* USE_FULL_ASSERT */
