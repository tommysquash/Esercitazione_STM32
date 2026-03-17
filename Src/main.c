/* USER CODE BEGIN Header */
/* USER CODE END Header */

#include "main.h"
#include <stdio.h>
#include <string.h>

#define I2C_SCL_Pin        LL_GPIO_PIN_8
#define I2C_SCL_GPIO_Port  GPIOB
#define I2C_SDA_Pin        LL_GPIO_PIN_9
#define I2C_SDA_GPIO_Port  GPIOB

/* USER CODE BEGIN PV */
volatile uint8_t lcd_running = 1;
/* USER CODE END PV */

UART_HandleTypeDef huart2;

void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);

void LCD_Pulse_EN(void);
void LCD_Send_Nibble(uint8_t nibble);
void LCD_WaitBusy(void);
void LCD_Send_Byte(uint8_t byte, uint8_t isData);
void LCD_Init(void);
void LCD_Print(const char *str);
void LCD_Set_Cursor(uint8_t row, uint8_t col);

static void    I2C_Start(void);
static void    I2C_Stop(void);
static uint8_t I2C_WriteByte(uint8_t byte);
static uint8_t I2C_ReadByte(uint8_t ack);

static uint8_t HTS221_ReadReg(uint8_t reg);
static void    HTS221_WriteReg(uint8_t reg, uint8_t val);
static void    HTS221_ReadRegs(uint8_t reg, uint8_t *buf, uint8_t len);
static void    HTS221_Init(void);
static float   HTS221_ReadTemperature(void);
static float   HTS221_ReadHumidity(void);

#define HTS221_ADDR_W       0xBE
#define HTS221_ADDR_R       0xBF
#define HTS221_WHO_AM_I     0x0F
#define HTS221_CTRL_REG1    0x20
#define HTS221_STATUS_REG   0x27
#define HTS221_HUM_OUT_L    0x28
#define HTS221_TEMP_OUT_L   0x2A
#define HTS221_H0_rH_x2     0x30
#define HTS221_H1_rH_x2     0x31
#define HTS221_T0_degC_x8   0x32
#define HTS221_T1_degC_x8   0x33
#define HTS221_T1_T0_MSB    0x35
#define HTS221_H0_T0_OUT_L  0x36
#define HTS221_H1_T0_OUT_L  0x3A
#define HTS221_T0_OUT_L     0x3C
#define HTS221_T1_OUT_L     0x3E
#define HTS221_MULTI        0x80

static int16_t H0_T0_out, H1_T0_out, T0_out, T1_out;
static float   H0_rh, H1_rh, T0_degC, T1_degC;

void LCD_Pulse_EN(void) {
    for (volatile int x = 0; x < 5;  x++);
    LL_GPIO_SetOutputPin(LCD_EN_GPIO_Port, LCD_EN_Pin);
    for (volatile int x = 0; x < 20; x++);
    LL_GPIO_ResetOutputPin(LCD_EN_GPIO_Port, LCD_EN_Pin);
    for (volatile int x = 0; x < 20; x++);
}

void LCD_Send_Nibble(uint8_t nibble) {
    if (nibble & 0x01) LL_GPIO_SetOutputPin(LCD_DB4_GPIO_Port, LCD_DB4_Pin);
    else               LL_GPIO_ResetOutputPin(LCD_DB4_GPIO_Port, LCD_DB4_Pin);
    if (nibble & 0x02) LL_GPIO_SetOutputPin(LCD_DB5_GPIO_Port, LCD_DB5_Pin);
    else               LL_GPIO_ResetOutputPin(LCD_DB5_GPIO_Port, LCD_DB5_Pin);
    if (nibble & 0x04) LL_GPIO_SetOutputPin(LCD_DB6_GPIO_Port, LCD_DB6_Pin);
    else               LL_GPIO_ResetOutputPin(LCD_DB6_GPIO_Port, LCD_DB6_Pin);
    if (nibble & 0x08) LL_GPIO_SetOutputPin(LCD_DB7_GPIO_Port, LCD_DB7_Pin);
    else               LL_GPIO_ResetOutputPin(LCD_DB7_GPIO_Port, LCD_DB7_Pin);
    LCD_Pulse_EN();
}

void LCD_WaitBusy(void) {
    uint8_t  isBusy = 1;
    uint32_t timeout = 50000;

    LL_GPIO_SetPinMode(LCD_DB4_GPIO_Port, LCD_DB4_Pin, LL_GPIO_MODE_INPUT);
    LL_GPIO_SetPinMode(LCD_DB5_GPIO_Port, LCD_DB5_Pin, LL_GPIO_MODE_INPUT);
    LL_GPIO_SetPinMode(LCD_DB6_GPIO_Port, LCD_DB6_Pin, LL_GPIO_MODE_INPUT);
    LL_GPIO_SetPinMode(LCD_DB7_GPIO_Port, LCD_DB7_Pin, LL_GPIO_MODE_INPUT);

    LL_GPIO_ResetOutputPin(LCD_RS_GPIO_Port, LCD_RS_Pin);
    LL_GPIO_SetOutputPin(LCD_RW_GPIO_Port, LCD_RW_Pin);

    while (isBusy && timeout-- > 0) {
        LL_GPIO_SetOutputPin(LCD_EN_GPIO_Port, LCD_EN_Pin);
        for (volatile int x = 0; x < 15; x++);
        isBusy = LL_GPIO_IsInputPinSet(LCD_DB7_GPIO_Port, LCD_DB7_Pin);
        LL_GPIO_ResetOutputPin(LCD_EN_GPIO_Port, LCD_EN_Pin);
        for (volatile int x = 0; x < 15; x++);
        LL_GPIO_SetOutputPin(LCD_EN_GPIO_Port, LCD_EN_Pin);
        for (volatile int x = 0; x < 15; x++);
        LL_GPIO_ResetOutputPin(LCD_EN_GPIO_Port, LCD_EN_Pin);
        for (volatile int x = 0; x < 15; x++);
    }

    LL_GPIO_ResetOutputPin(LCD_RW_GPIO_Port, LCD_RW_Pin);
    LL_GPIO_SetPinMode(LCD_DB4_GPIO_Port, LCD_DB4_Pin, LL_GPIO_MODE_OUTPUT);
    LL_GPIO_SetPinMode(LCD_DB5_GPIO_Port, LCD_DB5_Pin, LL_GPIO_MODE_OUTPUT);
    LL_GPIO_SetPinMode(LCD_DB6_GPIO_Port, LCD_DB6_Pin, LL_GPIO_MODE_OUTPUT);
    LL_GPIO_SetPinMode(LCD_DB7_GPIO_Port, LCD_DB7_Pin, LL_GPIO_MODE_OUTPUT);
}

void LCD_Send_Byte(uint8_t byte, uint8_t isData) {
    LCD_WaitBusy();
    LL_GPIO_ResetOutputPin(LCD_RW_GPIO_Port, LCD_RW_Pin);
    if (isData) LL_GPIO_SetOutputPin(LCD_RS_GPIO_Port, LCD_RS_Pin);
    else        LL_GPIO_ResetOutputPin(LCD_RS_GPIO_Port, LCD_RS_Pin);
    LCD_Send_Nibble(byte >> 4);
    LCD_Send_Nibble(byte & 0x0F);
}

void LCD_Init(void) {
    HAL_Delay(50);
    LL_GPIO_ResetOutputPin(LCD_RS_GPIO_Port, LCD_RS_Pin);
    LL_GPIO_ResetOutputPin(LCD_RW_GPIO_Port, LCD_RW_Pin);
    LCD_Send_Nibble(0x03); HAL_Delay(5);
    LCD_Send_Nibble(0x03); HAL_Delay(1);
    LCD_Send_Nibble(0x03); HAL_Delay(1);
    LCD_Send_Nibble(0x02); HAL_Delay(1);
    LCD_Send_Byte(0x28, 0);
    LCD_Send_Byte(0x0C, 0);
    LCD_Send_Byte(0x06, 0);
    LCD_Send_Byte(0x01, 0);
}

void LCD_Print(const char *str) {
    while (*str) LCD_Send_Byte((uint8_t)*str++, 1);
}

void LCD_Set_Cursor(uint8_t row, uint8_t col) {
    uint8_t addr = (row == 0) ? 0x00 : 0x40;
    LCD_Send_Byte(0x80 | (addr + col), 0);
}

#define I2C_DELAY() do { for(volatile int _i=0;_i<8;_i++); } while(0)

static void I2C_Start(void) {
    LL_GPIO_SetOutputPin(I2C_SDA_GPIO_Port, I2C_SDA_Pin);
    LL_GPIO_SetOutputPin(I2C_SCL_GPIO_Port, I2C_SCL_Pin);
    I2C_DELAY();
    LL_GPIO_ResetOutputPin(I2C_SDA_GPIO_Port, I2C_SDA_Pin);
    I2C_DELAY();
    LL_GPIO_ResetOutputPin(I2C_SCL_GPIO_Port, I2C_SCL_Pin);
    I2C_DELAY();
}

static void I2C_Stop(void) {
    LL_GPIO_ResetOutputPin(I2C_SDA_GPIO_Port, I2C_SDA_Pin);
    I2C_DELAY();
    LL_GPIO_SetOutputPin(I2C_SCL_GPIO_Port, I2C_SCL_Pin);
    I2C_DELAY();
    LL_GPIO_SetOutputPin(I2C_SDA_GPIO_Port, I2C_SDA_Pin);
    I2C_DELAY();
}

static uint8_t I2C_WriteByte(uint8_t byte) {
    for (int i = 7; i >= 0; i--) {
        if ((byte >> i) & 1) LL_GPIO_SetOutputPin(I2C_SDA_GPIO_Port, I2C_SDA_Pin);
        else                 LL_GPIO_ResetOutputPin(I2C_SDA_GPIO_Port, I2C_SDA_Pin);
        I2C_DELAY();
        LL_GPIO_SetOutputPin(I2C_SCL_GPIO_Port, I2C_SCL_Pin);
        I2C_DELAY();
        LL_GPIO_ResetOutputPin(I2C_SCL_GPIO_Port, I2C_SCL_Pin);
        I2C_DELAY();
    }
    LL_GPIO_SetOutputPin(I2C_SDA_GPIO_Port, I2C_SDA_Pin);
    I2C_DELAY();
    LL_GPIO_SetOutputPin(I2C_SCL_GPIO_Port, I2C_SCL_Pin);
    I2C_DELAY();
    uint8_t nack = LL_GPIO_IsInputPinSet(I2C_SDA_GPIO_Port, I2C_SDA_Pin);
    LL_GPIO_ResetOutputPin(I2C_SCL_GPIO_Port, I2C_SCL_Pin);
    I2C_DELAY();
    return nack;
}

static uint8_t I2C_ReadByte(uint8_t ack) {
    uint8_t data = 0;
    LL_GPIO_SetOutputPin(I2C_SDA_GPIO_Port, I2C_SDA_Pin);
    for (int i = 7; i >= 0; i--) {
        I2C_DELAY();
        LL_GPIO_SetOutputPin(I2C_SCL_GPIO_Port, I2C_SCL_Pin);
        I2C_DELAY();
        if (LL_GPIO_IsInputPinSet(I2C_SDA_GPIO_Port, I2C_SDA_Pin)) data |= (1 << i);
        LL_GPIO_ResetOutputPin(I2C_SCL_GPIO_Port, I2C_SCL_Pin);
        I2C_DELAY();
    }
    if (ack) LL_GPIO_ResetOutputPin(I2C_SDA_GPIO_Port, I2C_SDA_Pin);
    else     LL_GPIO_SetOutputPin(I2C_SDA_GPIO_Port, I2C_SDA_Pin);
    I2C_DELAY();
    LL_GPIO_SetOutputPin(I2C_SCL_GPIO_Port, I2C_SCL_Pin);
    I2C_DELAY();
    LL_GPIO_ResetOutputPin(I2C_SCL_GPIO_Port, I2C_SCL_Pin);
    I2C_DELAY();
    LL_GPIO_SetOutputPin(I2C_SDA_GPIO_Port, I2C_SDA_Pin);
    return data;
}

static uint8_t HTS221_ReadReg(uint8_t reg) {
    I2C_Start();
    I2C_WriteByte(HTS221_ADDR_W);
    I2C_WriteByte(reg);
    I2C_Start();
    I2C_WriteByte(HTS221_ADDR_R);
    uint8_t val = I2C_ReadByte(0);
    I2C_Stop();
    return val;
}

static void HTS221_WriteReg(uint8_t reg, uint8_t val) {
    I2C_Start();
    I2C_WriteByte(HTS221_ADDR_W);
    I2C_WriteByte(reg);
    I2C_WriteByte(val);
    I2C_Stop();
}

static void HTS221_ReadRegs(uint8_t reg, uint8_t *buf, uint8_t len) {
    I2C_Start();
    I2C_WriteByte(HTS221_ADDR_W);
    I2C_WriteByte(reg | HTS221_MULTI);
    I2C_Start();
    I2C_WriteByte(HTS221_ADDR_R);
    for (uint8_t i = 0; i < len; i++)
        buf[i] = I2C_ReadByte(i < (len - 1));
    I2C_Stop();
}

static void HTS221_Init(void) {
    HTS221_WriteReg(HTS221_CTRL_REG1, 0x81); /* PD=1, ODR=1Hz */
    HAL_Delay(10);

    uint8_t b[2];
    H0_rh = HTS221_ReadReg(HTS221_H0_rH_x2) / 2.0f;
    H1_rh = HTS221_ReadReg(HTS221_H1_rH_x2) / 2.0f;
    HTS221_ReadRegs(HTS221_H0_T0_OUT_L, b, 2);
    H0_T0_out = (int16_t)((b[1] << 8) | b[0]);
    HTS221_ReadRegs(HTS221_H1_T0_OUT_L, b, 2);
    H1_T0_out = (int16_t)((b[1] << 8) | b[0]);

    uint8_t msb = HTS221_ReadReg(HTS221_T1_T0_MSB);
    T0_degC = (float)(((msb & 0x03) << 8) | HTS221_ReadReg(HTS221_T0_degC_x8)) / 8.0f;
    T1_degC = (float)((((msb >> 2) & 0x03) << 8) | HTS221_ReadReg(HTS221_T1_degC_x8)) / 8.0f;
    HTS221_ReadRegs(HTS221_T0_OUT_L, b, 2);
    T0_out = (int16_t)((b[1] << 8) | b[0]);
    HTS221_ReadRegs(HTS221_T1_OUT_L, b, 2);
    T1_out = (int16_t)((b[1] << 8) | b[0]);
}

static float HTS221_ReadTemperature(void) {
    uint8_t b[2];
    HTS221_ReadRegs(HTS221_TEMP_OUT_L, b, 2);
    int16_t raw = (int16_t)((b[1] << 8) | b[0]);
    return T0_degC + (float)(raw - T0_out) * (T1_degC - T0_degC) / (float)(T1_out - T0_out);
}

static float HTS221_ReadHumidity(void) {
    uint8_t b[2];
    HTS221_ReadRegs(HTS221_HUM_OUT_L, b, 2);
    int16_t raw = (int16_t)((b[1] << 8) | b[0]);
    float h = H0_rh + (float)(raw - H0_T0_out) * (H1_rh - H0_rh) / (float)(H1_T0_out - H0_T0_out);
    if (h < 0.0f)   h = 0.0f;
    if (h > 100.0f) h = 100.0f;
    return h;
}

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_USART2_UART_Init();

    LCD_Init();
    LCD_Set_Cursor(0, 0); LCD_Print("  HTS221 Ready  ");
    LCD_Set_Cursor(1, 0); LCD_Print("  Temp + Humid  ");
    HAL_Delay(1500);
    LCD_Send_Byte(0x01, 0);

    if (HTS221_ReadReg(HTS221_WHO_AM_I) != 0xBC) {
        LCD_Set_Cursor(0, 0); LCD_Print("Sensor ERROR!   ");
        LCD_Set_Cursor(1, 0); LCD_Print("Check wiring!   ");
        char msg[] = "HTS221 non trovato!\r\n";
        HAL_UART_Transmit(&huart2, (uint8_t*)msg, strlen(msg), HAL_MAX_DELAY);
        while (1);
    }

    HTS221_Init();

    char buff[17];
    char uart_msg[48];

    while (1)
    {
        if (lcd_running == 1)
        {
            float temp = HTS221_ReadTemperature();
            float hum  = HTS221_ReadHumidity();

            int t_int = (int)temp;
            int t_dec = (int)((temp - t_int) * 10);
            int h_int = (int)hum;
            int h_dec = (int)((hum  - h_int) * 10);
            if (t_dec < 0) t_dec = -t_dec;

            LCD_Set_Cursor(0, 0);
            snprintf(buff, sizeof(buff), "Temp: %3d.%d \xDF""C  ", t_int, t_dec);
            LCD_Print(buff);

            LCD_Set_Cursor(1, 0);
            snprintf(buff, sizeof(buff), "Hum:  %3d.%d %%   ", h_int, h_dec);
            LCD_Print(buff);

            snprintf(uart_msg, sizeof(uart_msg),
                     "Temp: %d.%d C  Hum: %d.%d%%\r\n",
                     t_int, t_dec, h_int, h_dec);
            HAL_UART_Transmit(&huart2, (uint8_t*)uart_msg, strlen(uart_msg), HAL_MAX_DELAY);
        }

        HAL_Delay(1000);
    }
}

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
    __HAL_FLASH_SET_LATENCY(FLASH_LATENCY_1);
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState       = RCC_HSE_ON;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) Error_Handler();
    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_PCLK1;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_HSE;
    RCC_ClkInitStruct.SYSCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_HCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV1;
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1) != HAL_OK) Error_Handler();
}

static void MX_USART2_UART_Init(void)
{
    huart2.Instance                    = USART2;
    huart2.Init.BaudRate               = 115200;
    huart2.Init.WordLength             = UART_WORDLENGTH_8B;
    huart2.Init.StopBits               = UART_STOPBITS_1;
    huart2.Init.Parity                 = UART_PARITY_NONE;
    huart2.Init.Mode                   = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl              = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling           = UART_OVERSAMPLING_16;
    huart2.Init.OneBitSampling         = UART_ONE_BIT_SAMPLE_DISABLE;
    huart2.Init.ClockPrescaler         = UART_PRESCALER_DIV1;
    huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
    if (HAL_UART_Init(&huart2) != HAL_OK) Error_Handler();
}

static void MX_GPIO_Init(void)
{
    LL_GPIO_InitTypeDef GPIO_InitStruct = {0};

    LL_IOP_GRP1_EnableClock(LL_IOP_GRP1_PERIPH_GPIOC);
    LL_IOP_GRP1_EnableClock(LL_IOP_GRP1_PERIPH_GPIOF);
    LL_IOP_GRP1_EnableClock(LL_IOP_GRP1_PERIPH_GPIOA);
    LL_IOP_GRP1_EnableClock(LL_IOP_GRP1_PERIPH_GPIOB);

    LL_GPIO_ResetOutputPin(INTERNAL_LED_GPIO_Port, INTERNAL_LED_Pin);
    LL_GPIO_ResetOutputPin(LCD_DB4_GPIO_Port, LCD_DB4_Pin);
    LL_GPIO_ResetOutputPin(LCD_EN_GPIO_Port,  LCD_EN_Pin);
    LL_GPIO_ResetOutputPin(LCD_DB7_GPIO_Port, LCD_DB7_Pin);
    LL_GPIO_ResetOutputPin(LCD_DB5_GPIO_Port, LCD_DB5_Pin);
    LL_GPIO_ResetOutputPin(LCD_DB6_GPIO_Port, LCD_DB6_Pin);
    LL_GPIO_ResetOutputPin(LCD_RW_GPIO_Port,  LCD_RW_Pin);
    LL_GPIO_ResetOutputPin(LCD_RS_GPIO_Port,  LCD_RS_Pin);

    LL_GPIO_SetOutputPin(I2C_SCL_GPIO_Port, I2C_SCL_Pin);
    LL_GPIO_SetOutputPin(I2C_SDA_GPIO_Port, I2C_SDA_Pin);

    GPIO_InitStruct.Mode       = LL_GPIO_MODE_OUTPUT;
    GPIO_InitStruct.Speed      = LL_GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
    GPIO_InitStruct.Pull       = LL_GPIO_PULL_NO;
    GPIO_InitStruct.Pin = INTERNAL_LED_Pin; LL_GPIO_Init(INTERNAL_LED_GPIO_Port, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = LCD_DB4_Pin;      LL_GPIO_Init(LCD_DB4_GPIO_Port,      &GPIO_InitStruct);
    GPIO_InitStruct.Pin = LCD_EN_Pin;       LL_GPIO_Init(LCD_EN_GPIO_Port,        &GPIO_InitStruct);
    GPIO_InitStruct.Pin = LCD_DB7_Pin;      LL_GPIO_Init(LCD_DB7_GPIO_Port,       &GPIO_InitStruct);
    GPIO_InitStruct.Pin = LCD_DB5_Pin;      LL_GPIO_Init(LCD_DB5_GPIO_Port,       &GPIO_InitStruct);
    GPIO_InitStruct.Pin = LCD_DB6_Pin;      LL_GPIO_Init(LCD_DB6_GPIO_Port,       &GPIO_InitStruct);
    GPIO_InitStruct.Pin = LCD_RW_Pin;       LL_GPIO_Init(LCD_RW_GPIO_Port,        &GPIO_InitStruct);
    GPIO_InitStruct.Pin = LCD_RS_Pin;       LL_GPIO_Init(LCD_RS_GPIO_Port,        &GPIO_InitStruct);

    GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_OPENDRAIN;
    GPIO_InitStruct.Pull       = LL_GPIO_PULL_UP;
    GPIO_InitStruct.Pin = I2C_SCL_Pin; LL_GPIO_Init(I2C_SCL_GPIO_Port, &GPIO_InitStruct);
    GPIO_InitStruct.Pin = I2C_SDA_Pin; LL_GPIO_Init(I2C_SDA_GPIO_Port, &GPIO_InitStruct);

    LL_EXTI_InitTypeDef EXTI_InitStruct = {0};
    EXTI_InitStruct.Line_0_31   = LL_EXTI_LINE_13;
    EXTI_InitStruct.LineCommand = ENABLE;
    EXTI_InitStruct.Mode        = LL_EXTI_MODE_IT;
    EXTI_InitStruct.Trigger     = LL_EXTI_TRIGGER_RISING;
    LL_EXTI_Init(&EXTI_InitStruct);
    LL_GPIO_SetPinMode(GPIOC, LL_GPIO_PIN_13, LL_GPIO_MODE_INPUT);
    LL_GPIO_SetPinPull(GPIOC, LL_GPIO_PIN_13, LL_GPIO_PULL_NO);
    LL_EXTI_SetEXTISource(LL_EXTI_CONFIG_PORTC, LL_EXTI_CONFIG_LINE13);

    NVIC_SetPriority(EXTI4_15_IRQn, 0);
    NVIC_EnableIRQ(EXTI4_15_IRQn);
}

void EXTI4_15_IRQHandler(void)
{
    if (LL_EXTI_IsActiveRisingFlag_0_31(LL_EXTI_LINE_13) != RESET)
    {
        LL_EXTI_ClearRisingFlag_0_31(LL_EXTI_LINE_13);
        static uint32_t ultimo = 0;
        uint32_t adesso = HAL_GetTick();
        if ((adesso - ultimo) > 200) {
            lcd_running = !lcd_running;
            LL_GPIO_TogglePin(INTERNAL_LED_GPIO_Port, INTERNAL_LED_Pin);
            ultimo = adesso;
        }
    }
}

void Error_Handler(void) { __disable_irq(); while (1) {} }

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line) {}
#endif
