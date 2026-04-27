#include <stdio.h>
#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

#include "driver/gpio.h"
#include "esp_attr.h"

/* --- Hardware --- */
#define PIN_LED 15
#define PIN_BTN 4

#define GPIO_OUTPUT_LED_BITMASK (1ULL << PIN_LED)
#define GPIO_INPUT_BTN_BITMASK  (1ULL << PIN_BTN)

/* --- Tempos --- */
#define DEBOUNCE_TIME_MS     50
#define AUTO_OFF_DELAY_MS    10000
#define LONG_PRESS_TIME_MS   2000

/* --- Estado global --- */
static bool g_led_state = false;

/* --- Timers --- */
static TimerHandle_t debounce_timer = NULL;
static TimerHandle_t auto_off_timer = NULL;
static TimerHandle_t long_press_timer = NULL;

/* --- ISR --- */
static void IRAM_ATTR botao_isr_handler(void* arg) {
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;

    int level = gpio_get_level(PIN_BTN);

    if (level == 0) {
        gpio_intr_disable(PIN_BTN);

        xTimerStartFromISR(debounce_timer, &xHigherPriorityTaskWoken);
        xTimerStartFromISR(long_press_timer, &xHigherPriorityTaskWoken);

    } else {
        xTimerStopFromISR(long_press_timer, &xHigherPriorityTaskWoken);
    }

    if (xHigherPriorityTaskWoken) {
        portYIELD_FROM_ISR();
    }
}

/* --- Debounce (clique curto) --- */
void debounce_callback(TimerHandle_t xTimer) {

    if (gpio_get_level(PIN_BTN) == 0) {

        if (!g_led_state) {
            g_led_state = true;
            gpio_set_level(PIN_LED, 1);

            printf("LED ligado\n");
        } else {
            printf("Timer reiniciado\n");
        }

        // Reinicia temporizador de 10s
        xTimerStop(auto_off_timer, 0);
        xTimerStart(auto_off_timer, 0);
    }

    gpio_intr_enable(PIN_BTN);
}

/* --- Long press --- */
void long_press_callback(TimerHandle_t xTimer) {

    if (gpio_get_level(PIN_BTN) == 0) {

        g_led_state = false;
        gpio_set_level(PIN_LED, 0);

        printf("LED desligado (long press)\n");

        xTimerStop(auto_off_timer, 0);
    }
}

/* --- Auto-off --- */
void auto_off_callback(TimerHandle_t xTimer) {

    g_led_state = false;
    gpio_set_level(PIN_LED, 0);

    printf("LED desligado automaticamente\n");
}

/* --- GPIO --- */
void bsp_gpio_init(void) {

    gpio_config_t led_cfg = {
        .pin_bit_mask = GPIO_OUTPUT_LED_BITMASK,
        .mode = GPIO_MODE_OUTPUT
    };
    gpio_config(&led_cfg);

    gpio_config_t btn_cfg = {
        .pin_bit_mask = GPIO_INPUT_BTN_BITMASK,
        .mode = GPIO_MODE_INPUT,
        .intr_type = GPIO_INTR_ANYEDGE
    };
    gpio_config(&btn_cfg);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(PIN_BTN, botao_isr_handler, NULL);
}

/* --- MAIN --- */
void app_main(void) {

    bsp_gpio_init();
    gpio_set_level(PIN_LED, 0);

    debounce_timer = xTimerCreate(
        "debounce",
        pdMS_TO_TICKS(DEBOUNCE_TIME_MS),
        pdFALSE,
        NULL,
        debounce_callback
    );

    auto_off_timer = xTimerCreate(
        "auto_off",
        pdMS_TO_TICKS(AUTO_OFF_DELAY_MS),
        pdFALSE,
        NULL,
        auto_off_callback
    );

    long_press_timer = xTimerCreate(
        "long_press",
        pdMS_TO_TICKS(LONG_PRESS_TIME_MS),
        pdFALSE,
        NULL,
        long_press_callback
    );
}