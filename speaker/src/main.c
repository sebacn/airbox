/*
 * Step 1: play a test tone through the MAX98357A over I2S.
 *
 * I2S2 pins: PB12 = LRC, PB13 = BCLK, PB15 = DIN.
 * The KEY button (PA0) changes the mode: both, left, right, silence.
 * The blue LED (PC13) blinks slowly when running and quickly after an error.
 */
#include <stdbool.h>

#include "stm32f4xx_hal.h"
#include "tone.h"

#define SAMPLE_RATE 32000U
#define HALF_FRAMES 256U /* 8 ms of audio per half buffer */
#define DEBOUNCE_MS 30U

static I2S_HandleTypeDef hi2s2;
static DMA_HandleTypeDef hdma_i2s2_tx;
static int16_t audio[HALF_FRAMES * 2U * 2U]; /* two halves, two channels */
static tone_t tone;
static volatile tone_mode_t wanted_mode = TONE_BOTH;

static void fail(void)
{
    /* Works before the clocks are set up, so it does not use HAL_Delay(). */
    for (;;) {
        HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
        for (volatile uint32_t i = 0; i < SystemCoreClock / 100U; i++) {
        }
    }
}

static void check(HAL_StatusTypeDef status)
{
    if (status != HAL_OK) fail();
}

static void clocks_init(void)
{
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    /* 25 MHz crystal -> 96 MHz core, which also leaves an exact 48 MHz for USB. */
    RCC_OscInitTypeDef osc = {0};
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState = RCC_HSE_ON;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLM = 25;
    osc.PLL.PLLN = 192;
    osc.PLL.PLLP = RCC_PLLP_DIV2;
    osc.PLL.PLLQ = 4;
    check(HAL_RCC_OscConfig(&osc));

    RCC_ClkInitTypeDef clk = {0};
    clk.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    check(HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_3));

    /* 25 MHz / 25 * 256 / 5 = 51.2 MHz, and 51.2 MHz / 50 / 32 bits = exactly 32 kHz. */
    RCC_PeriphCLKInitTypeDef periph = {0};
    periph.PeriphClockSelection = RCC_PERIPHCLK_I2S;
    periph.PLLI2S.PLLI2SM = 25;
    periph.PLLI2S.PLLI2SN = 256;
    periph.PLLI2S.PLLI2SR = 5;
    check(HAL_RCCEx_PeriphCLKConfig(&periph));
}

static void gpio_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    GPIO_InitTypeDef led = {0};
    led.Pin = GPIO_PIN_13;
    led.Mode = GPIO_MODE_OUTPUT_PP;
    led.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET); /* LED is on when low */
    HAL_GPIO_Init(GPIOC, &led);

    GPIO_InitTypeDef key = {0};
    key.Pin = GPIO_PIN_0;
    key.Mode = GPIO_MODE_INPUT;
    key.Pull = GPIO_PULLUP; /* KEY connects PA0 to ground */
    HAL_GPIO_Init(GPIOA, &key);
}

/* Called by HAL_I2S_Init(). */
void HAL_I2S_MspInit(I2S_HandleTypeDef *hi2s)
{
    if (hi2s->Instance != SPI2) return;

    __HAL_RCC_SPI2_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();

    GPIO_InitTypeDef pins = {0};
    pins.Pin = GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_15;
    pins.Mode = GPIO_MODE_AF_PP;
    pins.Pull = GPIO_NOPULL;
    pins.Speed = GPIO_SPEED_FREQ_MEDIUM;
    pins.Alternate = GPIO_AF5_SPI2;
    HAL_GPIO_Init(GPIOB, &pins);

    hdma_i2s2_tx.Instance = DMA1_Stream4;
    hdma_i2s2_tx.Init.Channel = DMA_CHANNEL_0;
    hdma_i2s2_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
    hdma_i2s2_tx.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_i2s2_tx.Init.MemInc = DMA_MINC_ENABLE;
    hdma_i2s2_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    hdma_i2s2_tx.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    hdma_i2s2_tx.Init.Mode = DMA_CIRCULAR;
    hdma_i2s2_tx.Init.Priority = DMA_PRIORITY_HIGH;
    hdma_i2s2_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
    check(HAL_DMA_Init(&hdma_i2s2_tx));
    __HAL_LINKDMA(hi2s, hdmatx, hdma_i2s2_tx);

    HAL_NVIC_SetPriority(DMA1_Stream4_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(DMA1_Stream4_IRQn);
}

static void i2s_init(void)
{
    hi2s2.Instance = SPI2;
    hi2s2.Init.Mode = I2S_MODE_MASTER_TX;
    hi2s2.Init.Standard = I2S_STANDARD_PHILIPS;
    hi2s2.Init.DataFormat = I2S_DATAFORMAT_16B;
    hi2s2.Init.MCLKOutput = I2S_MCLKOUTPUT_DISABLE; /* the MAX98357A does not need MCLK */
    hi2s2.Init.AudioFreq = SAMPLE_RATE;
    hi2s2.Init.CPOL = I2S_CPOL_LOW;
    hi2s2.Init.ClockSource = I2S_CLOCK_PLL;
    hi2s2.Init.FullDuplexMode = I2S_FULLDUPLEXMODE_DISABLE;
    check(HAL_I2S_Init(&hi2s2));
}

static void fill(int16_t *half)
{
    static tone_mode_t mode = TONE_BOTH;
    if (mode != wanted_mode) {
        mode = wanted_mode;
        tone_set_mode(&tone, mode);
    }
    tone_render(&tone, half, HALF_FRAMES);
}

void HAL_I2S_TxHalfCpltCallback(I2S_HandleTypeDef *hi2s)
{
    (void)hi2s;
    fill(&audio[0]);
}

void HAL_I2S_TxCpltCallback(I2S_HandleTypeDef *hi2s)
{
    (void)hi2s;
    fill(&audio[HALF_FRAMES * 2U]);
}

void HAL_I2S_ErrorCallback(I2S_HandleTypeDef *hi2s)
{
    (void)hi2s;
    fail();
}

void DMA1_Stream4_IRQHandler(void) { HAL_DMA_IRQHandler(&hdma_i2s2_tx); }
void SysTick_Handler(void) { HAL_IncTick(); }

int main(void)
{
    HAL_Init();
    gpio_init();
    clocks_init();
    i2s_init();

    tone_init(&tone, SAMPLE_RATE);
    fill(&audio[0]);
    fill(&audio[HALF_FRAMES * 2U]);
    check(HAL_I2S_Transmit_DMA(&hi2s2, (uint16_t *)audio, sizeof audio / sizeof audio[0]));

    bool stable = false, last = false;
    uint32_t changed_at = 0, blinked_at = 0;
    for (;;) {
        uint32_t now = HAL_GetTick();

        bool pressed = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_RESET;
        if (pressed != last) {
            last = pressed;
            changed_at = now;
        } else if (pressed != stable && now - changed_at >= DEBOUNCE_MS) {
            stable = pressed;
            if (pressed) wanted_mode = (tone_mode_t)((wanted_mode + 1) % TONE_MODE_COUNT);
        }

        if (now - blinked_at >= 500U) {
            blinked_at = now;
            HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
        }
    }
}
