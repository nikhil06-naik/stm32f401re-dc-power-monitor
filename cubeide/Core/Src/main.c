/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Intelligent DC Power Supply Monitoring System
  *                   STM32F401RE (HSI 16 MHz) + ACS712-5A + 16x2 LCD (4-bit)
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum {
  FAULT_NONE        = 0,
  FAULT_OVERVOLTAGE = 1,
  FAULT_OVERCURRENT = 2,
  FAULT_BOTH        = 3
} MonitorFaultState;

typedef struct {
  float             v_supply;
  float             current_a;
  float             power_w;
  MonitorFaultState fault;
  bool              alert_active;
} MonitorReading;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* Sensor & ADC calibration constants */
#define MONITOR_ADC_VREF             3.3f
#define MONITOR_ADC_MAX_COUNT        4095.0f
#define MONITOR_DIVIDER_R1_OHM       40000.0f  /* R4 = 40 kOhm */
#define MONITOR_DIVIDER_R2_OHM       10000.0f  /* R5 = 10 kOhm */
#define MONITOR_CURRENT_ZERO_V       2.50f     /* ACS712-5A at VCC = 5V */
#define MONITOR_CURRENT_SENS_V_PER_A 0.185f    /* 185 mV/A */

/* Fault thresholds */
#define MONITOR_OVERVOLTAGE_LIMIT_V  13.0f
#define MONITOR_OVERCURRENT_LIMIT_A  1.0f

/* Sampling & display timing */
#define ADC_SAMPLE_COUNT             8U
#define ADC_POLL_TIMEOUT_MS          50U
#define LCD_REFRESH_MS               500U
#define LCD_COLS                     16U

/* Pin assignments (no CubeMX User Labels required) */
#define ALERT_PORT                   GPIOA
#define FAULT_LED_PIN                GPIO_PIN_8
#define BUZZER_PIN                   GPIO_PIN_9

#define LCD_PORT                     GPIOB
#define LCD_D4_PIN                   GPIO_PIN_0
#define LCD_D5_PIN                   GPIO_PIN_1
#define LCD_D6_PIN                   GPIO_PIN_2
#define LCD_D7_PIN                   GPIO_PIN_3
#define LCD_RS_PIN                   GPIO_PIN_4
#define LCD_EN_PIN                   GPIO_PIN_5
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
/* USER CODE BEGIN PFP */
static void     LCD_Init(void);
static void     LCD_PrintLine(uint8_t row, const char *str);
static uint16_t ADC_ReadChannelAvg(uint32_t channel, uint8_t samples);
static void     Monitor_Compute(uint16_t adc_v, uint16_t adc_i, MonitorReading *out);
static void     Monitor_FormatDisplay(const MonitorReading *r, char *line1, size_t n1,
                                      char *line2, size_t n2);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* ---------- 4-bit HD44780 / LM016L LCD Driver (PB0-PB5, RW -> GND) ---------- */
static void lcd_delay_us(uint32_t us)
{
  uint32_t cycles_per_us = SystemCoreClock / 4000000U;
  if (cycles_per_us == 0U)
  {
    cycles_per_us = 1U;
  }
  volatile uint32_t count = cycles_per_us * us;
  while (count > 0U)
  {
    count--;
  }
}

static void lcd_pulse_enable(void)
{
  HAL_GPIO_WritePin(LCD_PORT, LCD_EN_PIN, GPIO_PIN_SET);
  lcd_delay_us(2U);
  HAL_GPIO_WritePin(LCD_PORT, LCD_EN_PIN, GPIO_PIN_RESET);
  lcd_delay_us(60U);
}

static void lcd_write_nibble(uint8_t nibble)
{
  HAL_GPIO_WritePin(LCD_PORT, LCD_D4_PIN, ((nibble >> 0U) & 0x01U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LCD_PORT, LCD_D5_PIN, ((nibble >> 1U) & 0x01U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LCD_PORT, LCD_D6_PIN, ((nibble >> 2U) & 0x01U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LCD_PORT, LCD_D7_PIN, ((nibble >> 3U) & 0x01U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
  lcd_pulse_enable();
}

static void lcd_send_byte(uint8_t value, GPIO_PinState rs_state)
{
  HAL_GPIO_WritePin(LCD_PORT, LCD_RS_PIN, rs_state);
  lcd_write_nibble((uint8_t)((value >> 4U) & 0x0FU));
  lcd_write_nibble((uint8_t)(value & 0x0FU));
}

static void lcd_send_cmd(uint8_t cmd)
{
  lcd_send_byte(cmd, GPIO_PIN_RESET);
  if ((cmd == 0x01U) || (cmd == 0x02U))
  {
    HAL_Delay(2U);
  }
}

static void LCD_Init(void)
{
  HAL_GPIO_WritePin(LCD_PORT, LCD_RS_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LCD_PORT, LCD_EN_PIN, GPIO_PIN_RESET);
  HAL_Delay(50U);

  lcd_write_nibble(0x03U);
  HAL_Delay(5U);
  lcd_write_nibble(0x03U);
  HAL_Delay(5U);
  lcd_write_nibble(0x03U);
  HAL_Delay(1U);
  lcd_write_nibble(0x02U); /* Switch to 4-bit mode */
  HAL_Delay(1U);

  lcd_send_cmd(0x28U); /* 4-bit, 2 lines, 5x8 */
  lcd_send_cmd(0x0CU); /* Display ON, cursor OFF */
  lcd_send_cmd(0x06U); /* Entry mode: increment */
  lcd_send_cmd(0x01U); /* Clear display */
}

static void LCD_PrintLine(uint8_t row, const char *str)
{
  lcd_send_cmd((row == 0U) ? 0x80U : 0xC0U);
  uint8_t col = 0U;
  if (str != NULL)
  {
    while ((*str != '\0') && (col < LCD_COLS))
    {
      lcd_send_byte((uint8_t)(*str++), GPIO_PIN_SET);
      col++;
    }
  }
  while (col < LCD_COLS)
  {
    lcd_send_byte((uint8_t)' ', GPIO_PIN_SET);
    col++;
  }
}

/* ---------- ADC Multi-Channel Averaged Polling ---------- */
static uint16_t ADC_ReadChannelAvg(uint32_t channel, uint8_t samples)
{
  ADC_ChannelConfTypeDef sConfig = {0};
  sConfig.Channel      = channel;
  sConfig.Rank         = 1U;
  sConfig.SamplingTime = ADC_SAMPLETIME_84CYCLES;

  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  if (samples == 0U)
  {
    samples = 1U;
  }

  uint32_t sum = 0U;
  uint8_t valid = 0U;

  for (uint8_t i = 0U; i < samples; i++)
  {
    if (HAL_ADC_Start(&hadc1) == HAL_OK)
    {
      if (HAL_ADC_PollForConversion(&hadc1, ADC_POLL_TIMEOUT_MS) == HAL_OK)
      {
        sum += HAL_ADC_GetValue(&hadc1);
        valid++;
      }
      (void)HAL_ADC_Stop(&hadc1);
    }
  }

  return (valid == 0U) ? 0U : (uint16_t)(sum / valid);
}

/* ---------- Measurement, Fault Logic & 16-Char Formatting ---------- */
static float clamp_float(float val, float min_v, float max_v)
{
  if (val < min_v) return min_v;
  if (val > max_v) return max_v;
  return val;
}

static void Monitor_Compute(uint16_t adc_v, uint16_t adc_i, MonitorReading *out)
{
  if (adc_v > 4095U) adc_v = 4095U;
  if (adc_i > 4095U) adc_i = 4095U;

  const float divider_gain =
      (MONITOR_DIVIDER_R1_OHM + MONITOR_DIVIDER_R2_OHM) / MONITOR_DIVIDER_R2_OHM;

  const float v_adc    = ((float)adc_v * MONITOR_ADC_VREF) / MONITOR_ADC_MAX_COUNT;
  const float v_supply = v_adc * divider_gain;

  const float v_sensor = ((float)adc_i * MONITOR_ADC_VREF) / MONITOR_ADC_MAX_COUNT;
  float current_a      = (v_sensor - MONITOR_CURRENT_ZERO_V) / MONITOR_CURRENT_SENS_V_PER_A;
  if (current_a < 0.0f)
  {
    current_a = 0.0f;
  }

  const float power_w    = v_supply * current_a;
  const bool overvoltage = (v_supply > MONITOR_OVERVOLTAGE_LIMIT_V);
  const bool overcurrent = (current_a > MONITOR_OVERCURRENT_LIMIT_A);

  MonitorFaultState fault = FAULT_NONE;
  if (overvoltage && overcurrent)
  {
    fault = FAULT_BOTH;
  }
  else if (overvoltage)
  {
    fault = FAULT_OVERVOLTAGE;
  }
  else if (overcurrent)
  {
    fault = FAULT_OVERCURRENT;
  }

  out->v_supply     = v_supply;
  out->current_a    = current_a;
  out->power_w      = power_w;
  out->fault        = fault;
  out->alert_active = (overvoltage || overcurrent);
}

static const char *Monitor_FaultLabel(MonitorFaultState fault)
{
  switch (fault)
  {
    case FAULT_OVERVOLTAGE: return "OVERVOLT";
    case FAULT_OVERCURRENT: return "OVERCURR";
    case FAULT_BOTH:        return "BOTH FLT";
    case FAULT_NONE:
    default:                return "NORMAL  ";
  }
}

static void Monitor_FormatDisplay(const MonitorReading *r, char *line1, size_t n1,
                                  char *line2, size_t n2)
{
  const float v_disp = clamp_float(r->v_supply, 0.0f, 99.9f);
  const float i_disp = clamp_float(r->current_a, 0.0f, 9.99f);
  const float p_disp = clamp_float(r->power_w, 0.0f, 999.0f);

  const int v_d10  = (int)(v_disp * 10.0f + 0.5f);
  const int i_c100 = (int)(i_disp * 100.0f + 0.5f);

  (void)snprintf(line1, n1, "V:%2d.%1dV I:%1d.%02dA ",
                 v_d10 / 10, v_d10 % 10,
                 i_c100 / 100, i_c100 % 100);

  const char *label = Monitor_FaultLabel(r->fault);

  if (p_disp < 10.0f)
  {
    const int p_c100 = (int)(p_disp * 100.0f + 0.5f);
    if (p_c100 >= 1000)
    {
      const int p_d10 = (int)(p_disp * 10.0f + 0.5f);
      (void)snprintf(line2, n2, "P:%2d.%1dW %-8.8s", p_d10 / 10, p_d10 % 10, label);
    }
    else
    {
      (void)snprintf(line2, n2, "P:%1d.%02dW %-8.8s", p_c100 / 100, p_c100 % 100, label);
    }
  }
  else if (p_disp < 100.0f)
  {
    const int p_d10 = (int)(p_disp * 10.0f + 0.5f);
    if (p_d10 >= 1000)
    {
      const int p_int = (int)(p_disp + 0.5f);
      (void)snprintf(line2, n2, "P:%3d.W %-8.8s", p_int, label);
    }
    else
    {
      (void)snprintf(line2, n2, "P:%2d.%1dW %-8.8s", p_d10 / 10, p_d10 % 10, label);
    }
  }
  else
  {
    int p_int = (int)(p_disp + 0.5f);
    if (p_int > 999) p_int = 999;
    (void)snprintf(line2, n2, "P:%3d.W %-8.8s", p_int, label);
  }
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  /* USER CODE BEGIN 2 */
  LCD_Init();
  LCD_PrintLine(0U, "DC Power Monitor");
  LCD_PrintLine(1U, "STM32F401RE Init");
  HAL_Delay(1000U);

  MonitorReading reading;
  char lcd_line1[32];
  char lcd_line2[32];
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    const uint16_t adc_voltage = ADC_ReadChannelAvg(ADC_CHANNEL_0, ADC_SAMPLE_COUNT);
    const uint16_t adc_current = ADC_ReadChannelAvg(ADC_CHANNEL_1, ADC_SAMPLE_COUNT);

    Monitor_Compute(adc_voltage, adc_current, &reading);

    const GPIO_PinState alert_pin =
        reading.alert_active ? GPIO_PIN_SET : GPIO_PIN_RESET;
    HAL_GPIO_WritePin(ALERT_PORT, FAULT_LED_PIN, alert_pin);
    HAL_GPIO_WritePin(ALERT_PORT, BUZZER_PIN, alert_pin);

    Monitor_FormatDisplay(&reading, lcd_line1, sizeof(lcd_line1),
                          lcd_line2, sizeof(lcd_line2));
    LCD_PrintLine(0U, lcd_line1);
    LCD_PrintLine(1U, lcd_line2);

    HAL_Delay(LCD_REFRESH_MS);
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV2;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_0;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_3CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3
                          |GPIO_PIN_4|GPIO_PIN_5, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8|GPIO_PIN_9, GPIO_PIN_RESET);

  /*Configure GPIO pins : PB0 PB1 PB2 PB3
                           PB4 PB5 */
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3
                          |GPIO_PIN_4|GPIO_PIN_5;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : PA8 PA9 */
  GPIO_InitStruct.Pin = GPIO_PIN_8|GPIO_PIN_9;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  __disable_irq();
  HAL_GPIO_WritePin(ALERT_PORT, FAULT_LED_PIN, GPIO_PIN_SET);
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  (void)file;
  (void)line;
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
