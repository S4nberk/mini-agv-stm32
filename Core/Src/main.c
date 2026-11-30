/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Mini AGV Kontrol Yazilimi (Bluetooth + PWM + Encoder + Engel)
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"
#include <stdio.h>
#include <string.h>

/* Donanim Birimi Tanimlari (CubeMX tarafindan otomatik uretilir) */
TIM_HandleTypeDef htim1; // Motor PWM
TIM_HandleTypeDef htim2; // Hardware Encoder
TIM_HandleTypeDef htim3; // Ultrasonik sensor mikrosaniye sayaci
UART_HandleTypeDef huart1; // Bluetooth (HC-05 / HC-06)

/* USER CODE BEGIN PV */
#define ENCODER_PPR         360.0f  // Enkoderin 1 turdaki darbe sayisi (donanima gore guncellenecek)
#define SAFE_DISTANCE_CM    20      // Engel durdurma siniri (cm)
#define DEFAULT_PWM_DUTY    700     // 0 - 1000 arasi varsayilan motor hizi (%70)

uint8_t rx_byte;                    // UART'tan gelen tek baytlik tampon
volatile char agv_command = 'S';    // 'F': Ileri, 'B': Geri, 'S': Dur
uint16_t motor_pwm = DEFAULT_PWM_DUTY;

int16_t prev_encoder_cnt = 0;       // Bir onceki olcumdeki enkoder sayaci
uint32_t last_telemetry_ms = 0;     // Son veri gonderme zamani
/* USER CODE END PV */

void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM1_Init(void);
static void MX_TIM2_Init(void);
static void MX_TIM3_Init(void);
static void MX_USART1_UART_Init(void);

/* USER CODE BEGIN PFP */
uint32_t Read_Distance_CM(void);
float Calculate_Encoder_RPM(uint32_t dt_ms);
void AGV_Motor_Drive(char cmd, uint16_t pwm, uint32_t distance_cm);
/* USER CODE END PFP */

int main(void)
{
  HAL_Init();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_TIM1_Init();
  MX_TIM2_Init();
  MX_TIM3_Init();
  MX_USART1_UART_Init();

  /* USER CODE BEGIN 2 */
  // 1. Motor PWM sinyalini baslat
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);

  // 2. Donanimsal Enkoder sayacini baslat
  HAL_TIM_Encoder_Start(&htim2, TIM_CHANNEL_ALL);

  // 3. Mesafe olcumu icin mikrosaniye sayacini baslat
  HAL_TIM_Base_Start(&htim3);

  // 4. Bluetooth'tan kesme (Interrupt) ile ilk karakteri beklemeye basla
  HAL_UART_Receive_IT(&huart1, &rx_byte, 1);

  char tx_buffer[64];
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // 1. Anlik engel mesafesini olc
    uint32_t distance = Read_Distance_CM();

    // 2. Gelen komuta ve engel durumuna gore motoru sur
    AGV_Motor_Drive(agv_command, motor_pwm, distance);

    // 3. Sistemi kilitlemeden her 200 ms'de bir telefona hiz ve mesafe yolla
    uint32_t now = HAL_GetTick();
    if (now - last_telemetry_ms >= 200)
    {
      uint32_t dt = now - last_telemetry_ms;
      last_telemetry_ms = now;

      float rpm = Calculate_Encoder_RPM(dt);

      int len = snprintf(tx_buffer, sizeof(tx_buffer),
                         "CMD:%c | RPM:%.1f | DIST:%lu cm\r\n",
                         agv_command, rpm, distance);

      HAL_UART_Transmit(&huart1, (uint8_t*)tx_buffer, len, 50);
    }
    /* USER CODE END WHILE */
  }
}

/* USER CODE BEGIN 4 */

// Bluetooth'tan yeni bir harf geldiginde otomatik tetiklenen kesme fonksiyonu
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    if (rx_byte == 'F' || rx_byte == 'B' || rx_byte == 'S')
    {
      agv_command = (char)rx_byte;
    }
    // Bir sonraki karakteri yakalamak icin kesmeyi yeniden kur
    HAL_UART_Receive_IT(&huart1, &rx_byte, 1);
  }
}

// L298N Motor Surucu ve Engel Guvenlik Kilidi
void AGV_Motor_Drive(char cmd, uint16_t pwm, uint32_t distance_cm)
{
  // Engel 20 cm'den yakinsa ve arac ileri gitmeye calisiyorsa kilitle
  if (distance_cm > 0 && distance_cm < SAFE_DISTANCE_CM && cmd == 'F')
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET); // IN1 = 0
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET); // IN2 = 0
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);      // Hiz = 0

    // Buzzer ve Uyari LED'ini aktif et
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET); // Blue Pill LED aktif-dusuk
    return;
  }

  // Engel tehlikesi yoksa uyariyi kapat
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);

  if (cmd == 'F') // Ileri
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);   // IN1 = 1
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET); // IN2 = 0
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, pwm);
  }
  else if (cmd == 'B') // Geri
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET); // IN1 = 0
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_SET);   // IN2 = 1
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, pwm);
  }
  else // 'S' -> Dur
  {
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);
  }
}

// Donanim sayacindaki darbe farkindan RPM hesaplama
float Calculate_Encoder_RPM(uint32_t dt_ms)
{
  int16_t current_cnt = (int16_t)__HAL_TIM_GET_COUNTER(&htim2);
  int16_t delta_ticks = current_cnt - prev_encoder_cnt;
  prev_encoder_cnt = current_cnt;

  float revolutions = (float)delta_ticks / ENCODER_PPR;
  float minutes = (float)dt_ms / 60000.0f;

  return revolutions / minutes;
}

// HC-SR04 Ultrasonik Mesafe Olcumu (1 tick = 1 us ayarli TIM3 ile)
uint32_t Read_Distance_CM(void)
{
  // 10 mikrosaniyelik Trig darbesi gonder
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_SET);
  __HAL_TIM_SET_COUNTER(&htim3, 0);
  while (__HAL_TIM_GET_COUNTER(&htim3) < 10);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_4, GPIO_PIN_RESET);

  // Echo pininin yukselmesini bekle (timeout korumali)
  uint32_t timeout = 30000;
  while (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5) == GPIO_PIN_RESET && timeout--);
  if (timeout == 0) return 999;

  __HAL_TIM_SET_COUNTER(&htim3, 0);
  timeout = 30000;
  while (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_5) == GPIO_PIN_SET && timeout--);

  uint32_t pulse_us = __HAL_TIM_GET_COUNTER(&htim3);
  return pulse_us / 58; // Ses hizina gore cm donusumu
}
/* USER CODE END 4 */