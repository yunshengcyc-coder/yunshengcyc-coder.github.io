#include "user_app.h"
#include <stdio.h>

/* =====================================================================
 *  Water temperature control system - firmware
 *  STM32F103C8T6 @ 72 MHz, STM32CubeMX HAL project
 *
 *  Pin map (must match the PCB netlist):
 *    PA0  = DS18B20 data (DQ), 4.7k pull-up to 3.3V on board
 *    PA1  = relay IN  (jumper on H = HIGH level trigger: HIGH = heater ON)
 *    PA2/PA3/PA4 = keys (temperature +, temperature -, confirm)
 *    PB11 = LCD1602 RS
 *    PB10 = LCD1602 E
 *    PB0  = LCD1602 D4
 *    PB1  = LCD1602 D5
 *    PA6  = LCD1602 D6
 *    PA7  = LCD1602 D7
 *    (LCD RW is tied to GND on the board - write only)
 *    PB6  = TM1637 CLK
 *    PB7  = TM1637 DIO
 *    PA9  = USART1 TX  (to CH340)
 *    PA10 = USART1 RX  (to CH340)
 * ===================================================================== */

/* ---------------- pin definitions ---------------- */
#define DS18B20_PORT  GPIOA
#define DS18B20_PIN   GPIO_PIN_0

#define RELAY_PORT    GPIOA
#define RELAY_PIN     GPIO_PIN_1

#define KEY1_PORT     GPIOA
#define KEY1_PIN      GPIO_PIN_2
#define KEY2_PORT     GPIOA
#define KEY2_PIN      GPIO_PIN_3
#define KEY3_PORT     GPIOA
#define KEY3_PIN      GPIO_PIN_4

#define LCD_RS_PORT   GPIOB
#define LCD_RS_PIN    GPIO_PIN_11
#define LCD_E_PORT    GPIOB
#define LCD_E_PIN     GPIO_PIN_10
#define LCD_D4_PORT   GPIOB
#define LCD_D4_PIN    GPIO_PIN_0
#define LCD_D5_PORT   GPIOB
#define LCD_D5_PIN    GPIO_PIN_1
#define LCD_D6_PORT   GPIOA
#define LCD_D6_PIN    GPIO_PIN_6
#define LCD_D7_PORT   GPIOA
#define LCD_D7_PIN    GPIO_PIN_7

#define TM_CLK_PORT   GPIOB
#define TM_CLK_PIN    GPIO_PIN_6
#define TM_DIO_PORT   GPIOB
#define TM_DIO_PIN    GPIO_PIN_7

/* ---------------- control parameters ---------------- */
#define SETPOINT_MIN  400   /* 40.0 C */
#define SETPOINT_MAX  900   /* 90.0 C */
#define SETPOINT_DEF  600   /* 60.0 C */

/* thermal model / feed-forward constants (1 L water, 100 W heater) */
#define PLANT_UA      0.9f
#define HEATER_PMAX   100.0f
#define T_AMBIENT     25.0f

/* PID gains */
#define PID_KP        0.35f
#define PID_KI        0.0006f
#define PID_KD        2.0f

/* relay time-proportional window = 10 s */
#define RELAY_WINDOW_MS 10000U

/* ---------------------------------------------------------------------
 * Relay trigger level  *** 重要 ***
 *
 * 你这块继电器模块的跳线要插在 H（高电平触发）：
 *       PA1 = 高电平 -> 继电器吸合 -> 加热通电
 *       PA1 = 低电平 -> 继电器断开
 *
 * 为什么不能用 L（低电平触发）：这类 5V 模块在 L 档时，光耦的发光二极管
 * 是接在 +5V 和 IN 之间的。STM32 输出高电平只有 3.3V，LED 两端还剩
 * 5V - 3.3V = 1.7V，仍然有电流流过 —— 结果就是"关不掉"，继电器一直吸合。
 * H 档时 LED 由 IN 直接驱动，3.3V 足够点亮，也能可靠关断。
 *
 * 附带好处：H 档更安全。单片机复位或引脚悬空时 PA1 是低电平，
 * 继电器处于断开状态，不会误加热。L 档的话复位瞬间会有误吸合的风险。
 * --------------------------------------------------------------------- */
#define RELAY_ON()    HAL_GPIO_WritePin(RELAY_PORT, RELAY_PIN, GPIO_PIN_SET)
#define RELAY_OFF()   HAL_GPIO_WritePin(RELAY_PORT, RELAY_PIN, GPIO_PIN_RESET)

/* ---------------- global state ---------------- */
static uint16_t g_setp = SETPOINT_DEF;   /* setpoint x10 (C) */
static int16_t  g_temp = 250;            /* measured temp x10 (C) */
static float    g_duty = 0.0f;
static float    g_integral = 0.0f;
static float    g_prev_err = 0.0f;

/* ---------------- microsecond delay via DWT ---------------- */
static void DWT_Init(void) {
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static void delay_us(uint32_t us) {
  uint32_t t0 = DWT->CYCCNT;
  uint32_t ticks = us * (SystemCoreClock / 1000000U);
  while ((DWT->CYCCNT - t0) < ticks) { }
}

/* =====================================================================
 *  GPIO setup (explicit, so it works regardless of CubeMX pin config)
 * ===================================================================== */
static void gpio_out(GPIO_TypeDef *port, uint16_t pin, uint32_t mode, uint32_t pull) {
  GPIO_InitTypeDef g = {0};
  g.Pin = pin;
  g.Mode = mode;
  g.Pull = pull;
  g.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(port, &g);
}

static void gpio_setup(void) {
  /* Make sure the GPIO port clocks are on. CubeMX only enables the ports
   * that are assigned in the .ioc, and the LCD/TM1637 pins live on GPIOB,
   * so we enable A/B/C explicitly here and never depend on the .ioc. */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();

  /* PA0: DS18B20 - open-drain (release = pulled high by 4.7k) */
  gpio_out(DS18B20_PORT, DS18B20_PIN, GPIO_MODE_OUTPUT_OD, GPIO_NOPULL);

  /* PA1: relay - push-pull. Start LOW = relay OFF (jumper on H, active-high) */
  gpio_out(RELAY_PORT, RELAY_PIN, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);
  RELAY_OFF();

  /* PA2/3/4: keys - input with internal pull-up */
  gpio_out(KEY1_PORT, KEY1_PIN, GPIO_MODE_INPUT, GPIO_PULLUP);
  gpio_out(KEY2_PORT, KEY2_PIN, GPIO_MODE_INPUT, GPIO_PULLUP);
  gpio_out(KEY3_PORT, KEY3_PIN, GPIO_MODE_INPUT, GPIO_PULLUP);

  /* LCD data/control - push-pull outputs */
  gpio_out(LCD_RS_PORT, LCD_RS_PIN, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);
  gpio_out(LCD_E_PORT,  LCD_E_PIN,  GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);
  gpio_out(LCD_D4_PORT, LCD_D4_PIN, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);
  gpio_out(LCD_D5_PORT, LCD_D5_PIN, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);
  gpio_out(LCD_D6_PORT, LCD_D6_PIN, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);
  gpio_out(LCD_D7_PORT, LCD_D7_PIN, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);

  /* PB6/7: TM1637.
   * NOTE: both pins are driven push-pull. Do NOT use GPIO_MODE_OUTPUT_OD here:
   * on STM32F1 the HAL ignores the Pull setting for output modes, so an
   * open-drain pin would have NO pull-up and CLK/DIO would be left floating
   * whenever we release them -> the TM1637 never sees valid clock edges.
   * (If you ever need true open-drain, add 10k pull-ups to 5V by hand.) */
  gpio_out(TM_CLK_PORT, TM_CLK_PIN, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);
  gpio_out(TM_DIO_PORT, TM_DIO_PIN, GPIO_MODE_OUTPUT_PP, GPIO_NOPULL);
}

/* =====================================================================
 *  DS18B20 (1-Wire)
 * ===================================================================== */
static void ds_write_bit(uint8_t bit) {
  HAL_GPIO_WritePin(DS18B20_PORT, DS18B20_PIN, GPIO_PIN_RESET);
  if (bit) { delay_us(2);  HAL_GPIO_WritePin(DS18B20_PORT, DS18B20_PIN, GPIO_PIN_SET); delay_us(60); }
  else     { delay_us(60); HAL_GPIO_WritePin(DS18B20_PORT, DS18B20_PIN, GPIO_PIN_SET); delay_us(2);  }
}

static uint8_t ds_read_bit(void) {
  uint8_t bit;
  HAL_GPIO_WritePin(DS18B20_PORT, DS18B20_PIN, GPIO_PIN_RESET);
  delay_us(2);
  HAL_GPIO_WritePin(DS18B20_PORT, DS18B20_PIN, GPIO_PIN_SET);   /* release */
  delay_us(8);
  bit = (HAL_GPIO_ReadPin(DS18B20_PORT, DS18B20_PIN) == GPIO_PIN_SET);
  delay_us(50);
  return bit;
}

static uint8_t ds_reset(void) {
  uint8_t ok;
  HAL_GPIO_WritePin(DS18B20_PORT, DS18B20_PIN, GPIO_PIN_RESET);
  delay_us(480);
  HAL_GPIO_WritePin(DS18B20_PORT, DS18B20_PIN, GPIO_PIN_SET);
  delay_us(60);
  ok = (HAL_GPIO_ReadPin(DS18B20_PORT, DS18B20_PIN) == GPIO_PIN_RESET);
  delay_us(420);
  return ok;
}

static void ds_write_byte(uint8_t b) {
  uint8_t i;
  for (i = 0; i < 8; i++) { ds_write_bit(b & 0x01); b >>= 1; }
}

static uint8_t ds_read_byte(void) {
  uint8_t b = 0, i;
  for (i = 0; i < 8; i++) { if (ds_read_bit()) b |= (1U << i); }
  return b;
}

/* Start a conversion. Returns 0 if there is no sensor on the bus.
 * Split into start/read so the main loop never blocks for 800 ms:
 * the keys and the relay keep working while the sensor converts. */
static uint8_t ds_start(void) {
  if (!ds_reset()) return 0;
  ds_write_byte(0xCC);   /* skip ROM */
  ds_write_byte(0x44);   /* start conversion (12 bit) */
  return 1;
}

/* Read the result of the conversion started above.
 * Returns temperature x10, or -1000 on error. */
static int16_t ds_read(void) {
  uint8_t lo, hi;
  int16_t raw;
  if (!ds_reset()) return -1000;
  ds_write_byte(0xCC);
  ds_write_byte(0xBE);   /* read scratchpad */
  lo = ds_read_byte();
  hi = ds_read_byte();
  raw = (int16_t)(((uint16_t)hi << 8) | lo);
  return (int16_t)((raw * 5 + 4) / 8);   /* 1/16 C -> 0.1 C */
}

/* =====================================================================
 *  LCD1602 (4-bit mode, RW tied to GND)
 * ===================================================================== */
static void lcd_nibble(uint8_t n) {
  HAL_GPIO_WritePin(LCD_D4_PORT, LCD_D4_PIN, (n & 0x01) ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LCD_D5_PORT, LCD_D5_PIN, (n & 0x02) ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LCD_D6_PORT, LCD_D6_PIN, (n & 0x04) ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LCD_D7_PORT, LCD_D7_PIN, (n & 0x08) ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(LCD_E_PORT, LCD_E_PIN, GPIO_PIN_SET);
  delay_us(2);
  HAL_GPIO_WritePin(LCD_E_PORT, LCD_E_PIN, GPIO_PIN_RESET);
  delay_us(50);
}

static void lcd_cmd(uint8_t c) {
  HAL_GPIO_WritePin(LCD_RS_PORT, LCD_RS_PIN, GPIO_PIN_RESET);
  lcd_nibble(c >> 4);
  lcd_nibble(c & 0x0F);
}

static void lcd_data(uint8_t d) {
  HAL_GPIO_WritePin(LCD_RS_PORT, LCD_RS_PIN, GPIO_PIN_SET);
  lcd_nibble(d >> 4);
  lcd_nibble(d & 0x0F);
}

static void lcd_init(void) {
  HAL_Delay(50);          /* wait for VDD to stabilize */
  HAL_GPIO_WritePin(LCD_RS_PORT, LCD_RS_PIN, GPIO_PIN_RESET);
  lcd_nibble(0x03); HAL_Delay(5);
  lcd_nibble(0x03); delay_us(150);
  lcd_nibble(0x03); delay_us(150);
  lcd_nibble(0x02); delay_us(150);   /* switch to 4-bit */
  lcd_cmd(0x28);   /* 4-bit, 2 lines, 5x8 */
  lcd_cmd(0x0C);   /* display on, cursor off, blink off */
  lcd_cmd(0x06);   /* auto-increment */
  lcd_cmd(0x01);   /* clear */
  HAL_Delay(2);
}

static void lcd_xy(uint8_t row, uint8_t col) {
  lcd_cmd(0x80 | (row ? 0x40 : 0x00) | col);
}

static void lcd_str(const char *s) { while (*s) lcd_data((uint8_t)(*s++)); }

/* print a value (x10) as "XX.X" with a leading space, e.g. 605 -> " 60.5" */
static void lcd_x10(int16_t v) {
  uint16_t u = (uint16_t)(v < 0 ? 0 : v);
  lcd_data(' ');
  lcd_data((uint8_t)('0' + (u / 100) % 10));
  lcd_data((uint8_t)('0' + (u / 10) % 10));
  lcd_data('.');
  lcd_data((uint8_t)('0' + u % 10));
}

/* print an integer 0..999 as " XX" (two digits + leading space) */
static void lcd_int(uint16_t v) {
  lcd_data(' ');
  lcd_data((uint8_t)('0' + (v / 10) % 10));
  lcd_data((uint8_t)('0' + v % 10));
}

static void lcd_update(int16_t t, uint16_t setp) {
  lcd_xy(0, 0);
  lcd_str("T:");
  lcd_x10(t);
  lcd_str("C ");
  lcd_xy(1, 0);
  lcd_str("Set:");
  lcd_int(setp / 10);
  lcd_str("C");
}

/* =====================================================================
 *  TM1637 4-digit display
 * ===================================================================== */
static const uint8_t SEG[10] = {
  0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F
};

static void tm_start(void) {
  HAL_GPIO_WritePin(TM_CLK_PORT, TM_CLK_PIN, GPIO_PIN_SET);
  HAL_GPIO_WritePin(TM_DIO_PORT, TM_DIO_PIN, GPIO_PIN_SET);
  delay_us(2);
  HAL_GPIO_WritePin(TM_DIO_PORT, TM_DIO_PIN, GPIO_PIN_RESET);
  delay_us(2);
}

static void tm_stop(void) {
  HAL_GPIO_WritePin(TM_CLK_PORT, TM_CLK_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(TM_DIO_PORT, TM_DIO_PIN, GPIO_PIN_RESET);
  delay_us(2);
  HAL_GPIO_WritePin(TM_CLK_PORT, TM_CLK_PIN, GPIO_PIN_SET);
  delay_us(2);
  HAL_GPIO_WritePin(TM_DIO_PORT, TM_DIO_PIN, GPIO_PIN_SET);
  delay_us(2);
}

static void tm_write_byte(uint8_t b) {
  uint8_t i;
  for (i = 0; i < 8; i++) {
    HAL_GPIO_WritePin(TM_CLK_PORT, TM_CLK_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(TM_DIO_PORT, TM_DIO_PIN, (b & 0x01) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    delay_us(2);
    HAL_GPIO_WritePin(TM_CLK_PORT, TM_CLK_PIN, GPIO_PIN_SET);
    delay_us(2);
    b >>= 1;
  }
  /* acknowledge clock (we ignore the ACK bit) */
  HAL_GPIO_WritePin(TM_CLK_PORT, TM_CLK_PIN, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(TM_DIO_PORT, TM_DIO_PIN, GPIO_PIN_SET);   /* release DIO */
  delay_us(2);
  HAL_GPIO_WritePin(TM_CLK_PORT, TM_CLK_PIN, GPIO_PIN_SET);
  delay_us(2);
  HAL_GPIO_WritePin(TM_CLK_PORT, TM_CLK_PIN, GPIO_PIN_RESET);
}

static void tm_write_digits(const uint8_t d[4]) {
  tm_start();
  tm_write_byte(0x40);   /* data command, auto-increment, write display */
  tm_stop();
  tm_start();
  tm_write_byte(0xC0);   /* start address 0 */
  tm_write_byte(d[0]);
  tm_write_byte(d[1]);
  tm_write_byte(d[2]);
  tm_write_byte(d[3]);
  tm_stop();
  tm_start();
  tm_write_byte(0x88 | 4);   /* display on, brightness 4/8 */
  tm_stop();
}

/* show temperature x10 as "XX.X" on 4 digits */
static void tm_show(int16_t t) {
  uint16_t u = (uint16_t)(t < 0 ? 0 : t);
  uint8_t d[4];
  d[0] = SEG[(u / 100) % 10];
  d[1] = SEG[(u / 10) % 10];
  d[2] = SEG[u % 10] | 0x80;   /* decimal point on digit 3 */
  d[3] = 0x00;
  tm_write_digits(d);
}

/* =====================================================================
 *  Keys (active-low, internal pull-up)
 * ===================================================================== */
static uint8_t key_level(void) {
  if (HAL_GPIO_ReadPin(KEY1_PORT, KEY1_PIN) == GPIO_PIN_RESET) return 1;
  if (HAL_GPIO_ReadPin(KEY2_PORT, KEY2_PIN) == GPIO_PIN_RESET) return 2;
  if (HAL_GPIO_ReadPin(KEY3_PORT, KEY3_PIN) == GPIO_PIN_RESET) return 3;
  return 0;
}

/* =====================================================================
 *  Init / Loop
 * ===================================================================== */
void APP_Init(void) {
  DWT_Init();
  gpio_setup();
  lcd_init();
  tm_show(0);
  lcd_update(g_temp, g_setp);
}

void APP_Loop(void) {
  uint32_t t_conv = HAL_GetTick() - 1000U;   /* so the first sample starts at once */
  uint32_t now;
  uint32_t phase, on_ms;
  uint8_t  busy = 0;
  uint8_t  k;
  int16_t  t;
  float    err, dff, dInc, out;

  for (;;) {
    now = HAL_GetTick();

    /* 1. relay: time-proportional control (jumper on H: HIGH = heater ON) */
    phase = now % RELAY_WINDOW_MS;
    on_ms = (uint32_t)(g_duty * (float)RELAY_WINDOW_MS);
    if (phase < on_ms) { RELAY_ON(); } else { RELAY_OFF(); }

    /* 2. keys: polled every 20 ms, so even a quick press is caught */
    k = key_level();
    if (k) {
      HAL_Delay(20);                       /* debounce */
      if (key_level() == k) {
        if (k == 1 && g_setp < SETPOINT_MAX) { g_setp += 10; }
        if (k == 2 && g_setp > SETPOINT_MIN) { g_setp -= 10; }
        if (k == 1 || k == 2) {
          lcd_update(g_temp, g_setp);
          printf("KEY%d -> Set=%d.%dC\r\n", k, g_setp / 10, g_setp % 10);
        }
        if (k == 3) {
          printf("KEY3 -> CONFIRM  Set=%d.%dC\r\n", g_setp / 10, g_setp % 10);
        }
        while (key_level()) HAL_Delay(10);   /* wait for release */
      }
    }

    /* 3. temperature + PID, non-blocking.
     *    start conversion -> wait 800 ms (handling keys meanwhile) -> read.
     *    sampling period = 1000 ms, which is what the PID gains are tuned for. */
    if (!busy) {
      if (now - t_conv >= 1000U) {
        if (ds_start()) { busy = 1; }
        else            { t_conv = now; }    /* no sensor: retry in 1 s */
      }
    } else if (now - t_conv >= 800U) {
      busy = 0;
      t = ds_read();
      if (t > -1000) {
        g_temp = t;

        /* PID (feed-forward + P + I + D), dt = 1 s */
        err  = (g_setp - g_temp) / 10.0f;             /* in C */
        dff  = PLANT_UA * ((g_setp / 10.0f) - T_AMBIENT) / HEATER_PMAX;
        dInc = PID_KI * err;
        out  = dff + PID_KP * err + (g_integral + dInc)
               + PID_KD * (err - g_prev_err);

        if (out > 1.0f)       out = 1.0f;
        else if (out < 0.0f)  out = 0.0f;
        else                  g_integral += dInc;
        g_prev_err = err;
        g_duty = out;

        /* display + serial print */
        lcd_update(g_temp, g_setp);
        tm_show(g_temp);
        printf("t=%lus  T=%d.%dC  Set=%dC  duty=%d%%\r\n",
               (unsigned long)(HAL_GetTick() / 1000U),
               g_temp / 10, g_temp % 10,
               g_setp / 10,
               (int)(g_duty * 100.0f));
      }
    }

    HAL_Delay(20);
  }
}
