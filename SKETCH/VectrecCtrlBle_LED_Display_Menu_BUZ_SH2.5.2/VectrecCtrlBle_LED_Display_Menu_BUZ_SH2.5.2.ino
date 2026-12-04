/*
 * Vectrex-X32 BLE/USB Joypad - firmware nRF52840 Ver. 2.5.2 + LED RING + OLED + MENU + SCREENSAVER + GAMES +BUZZ
 * By matixVision Salvatore Balestrieri (F) OTTOBRE 2026 LICENSE GLP V3 prg@matixvision.it
 * & Survival Hacking - Davide Gatti
 *
 * INSTALLAZIONE E CONFIGURAZIONE ARDUINO IDE
 *
 * In gestione schede su arduino IDE aggiungere questa repository:
 * https://adafruit.github.io/arduino-board-index/package_adafruit_index.json
 * e aggiungere la scheda: Adafruit nRF52
 *
 * Tipo Scheda: Adafruit Feather nRF52840 express
 *
 *
 *

 * - Doppia modalita': Bluetooth (BLE) e USB HID (cablato)
 * - Display SSD1306 128x32 (I2C): splash scorrevole -> nome BLE -> MENU -> SCREENSAVER
 * - Screensaver Pac-Man + fantasma dopo 2 minuti di inattivita' : #define SAVER_SOUND_ENABLED  false ' per silenziarlo
 * - Menu su display con 2 pulsanti (MENU + SELECT)
 *     - Bluetooth ON/OFF
 *     - Ring RGB ON/OFF
 *     - RF Power (0/4/8 dBm)
 *     - Luminosita' (0..255)
 *     - Invert X
 *     - Invert Y
 *     - Play Pong
 *     - Play Racer
 *     - Play Doom
 *     - Play Pac3D
 *     - Reset (reboot)
 * - Effetti random sul ring quando connesso (8 combinazioni)
 * - Cursore joystick che segue la direzione dello stick
 * - Esplosioni LED alla pressione dei pulsanti
 * - Supporto moduli pulsante a 3 pin (VCC/GND/OUT)
 */

/*
#include <Adafruit_TinyUSB.h>
#include <bluefruit.h>
#include <Adafruit_NeoPixel.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
*/

#include <bluefruit.h>
#include <Adafruit_NeoPixel.h>
#include "Adafruit_TinyUSB.h" 

//display SSD1306 128x32
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// Buzzer
//#include <tone.h>

/* ============================┌∩┐(◣_◢)┌∩┐=========================
                            CONFIGURAZIONE PIN
   ==============================✌(◕‿-)✌=========================== */

#define PIN_BTN_1   23      // 011 pulsante 1
#define PIN_BTN_2   3       // 115 pulsante 2
#define PIN_BTN_3   18      // 002 pulsante 3
#define PIN_BTN_4   2       // 010 pulsante 4

#define PIN_JOY_X   21      // 031 -> X resistivo
#define PIN_JOY_Y   20      // 029 -> Y resistivo
// Pulsante joystick su P1.00: NON esiste nella mappa pin della Feather nRF52840
// (D0..D33), quindi viene letto direttamente dai registri GPIO del chip.
#define JOY_SW_PORT 1       // porta GPIO (P1)
#define JOY_SW_PIN  0       // pin nella porta (.00)  -> P1.00
#define PIN_JOY_SW  0xFF    // segnaposto: indica "pin letto via registro"


#define PIN_LED_RING   1    // 024 ->  Din anello LED
#define LED_COUNT      16   //

// Pulsanti MENU (nudi, 2 fili, pull-up interno)
#define PIN_BTN_MENU    30   // 022 Pulsante M
#define PIN_BTN_SELECT  33   // 009 Pulsante S

// Buzzer (passivo o attivo)
#define PIN_BUZZER      11    // 006 Buzzer

// Display SSD1306 I2C (idx 29 = 017, idx 28 = 020)
#define OLED_SDA    29  //  017
#define OLED_SCL    28  //  020
#define OLED_WIDTH  128
#define OLED_HEIGHT 32 
#define OLED_ADDR   0x3C
#define OLED_RESET  -1


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                    CONFIGURAZIONE TIPO PULSANTI
   ==============================✌(◕‿-)✌=========================== */
// Modulo 3 pin (VCC/GND/OUT) con pull-up a bordo  -> true  / false
// Modulo 3 pin con pull-down a bordo             -> false / false
// Pulsante nudo 2 pin tra pin e GND              -> true  / true
// Pulsante nudo 2 pin tra pin e VCC              -> false / true
#define BUTTON_ACTIVE_LOW   false // default true
#define BUTTON_USE_PULLUP   false // default false

// Pulsante del joystick (PIN_JOY_SW): configurazione separata.
// Sul KY-023 lo switch chiude verso GND e spesso il pull-up non e' montato,
// quindi di default: attivo basso + pull-up interno.
#define JOY_SW_ACTIVE_LOW   true
#define JOY_SW_USE_PULLUP   true


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                          CONFIGURAZIONE JOYSTICK
   ==============================✌(◕‿-)✌=========================== */

/* ADC_DEADZONE	Comportamento
 * 0	Nessuna tolleranza → il minimo rumore del joystick produce valori non-zero (il cursore trema)
 * 3–5	Molto sensibile, leggero jitter
 * 8 (attuale)	Equilibrato per KY-023
 * 12–15	Poco sensibile, ma serve spingere di più
 * 20+	Solo movimenti decisi, ma perdi precisione
 * 30+	Serve spingere quasi a fondo corsa
*/

#define ADC_DEADZONE  8

// Centro calibrato automaticamente all'avvio
static int joy_x_center = 512;
static int joy_y_center = 512;
#define JOY_CALIB_SAMPLES  32



/* ============================┌∩┐(◣_◢)┌∩┐=========================
                           CONFIGURAZIONE PULSANTI
   ==============================✌(◕‿-)✌=========================== */

#define NUM_BUTTONS 5
#define DEBOUNCE_N  3

const uint8_t btn_pins[NUM_BUTTONS] =
{
  PIN_BTN_1, PIN_BTN_2, PIN_BTN_3, PIN_BTN_4, PIN_JOY_SW
};

// Livelli dei pulsanti 1-4 (usati anche dal gioco DOOM su PIN_BTN_1)
const int BTN_IDLE   = BUTTON_ACTIVE_LOW ? HIGH : LOW;
const int BTN_ACTIVE = BUTTON_ACTIVE_LOW ? LOW  : HIGH;

// Livelli del pulsante joystick
const int JOY_SW_IDLE   = JOY_SW_ACTIVE_LOW ? HIGH : LOW;
const int JOY_SW_ACTIVE = JOY_SW_ACTIVE_LOW ? LOW  : HIGH;

// Livello "premuto" e pull-up per ogni pulsante
const int  btn_active_lvl[NUM_BUTTONS] = { BTN_ACTIVE, BTN_ACTIVE, BTN_ACTIVE, BTN_ACTIVE, JOY_SW_ACTIVE };
const bool btn_pullup[NUM_BUTTONS]     = { BUTTON_USE_PULLUP, BUTTON_USE_PULLUP, BUTTON_USE_PULLUP,
                                           BUTTON_USE_PULLUP, JOY_SW_USE_PULLUP };

int btn_state[NUM_BUTTONS]     = { BTN_IDLE, BTN_IDLE, BTN_IDLE, BTN_IDLE, JOY_SW_IDLE };
uint8_t btn_count[NUM_BUTTONS] = { 0, 0, 0, 0, 0 };



/* ============================┌∩┐(◣_◢)┌∩┐=========================
                    PULSANTI MENU (nudi, pull-up interno)
   ==============================✌(◕‿-)✌=========================== */

#define NUM_MENU_BTNS      2
#define MENU_DEBOUNCE_N    3
#define MENU_LONGPRESS_MS  1200

#define IDX_MENU_BTN       0
#define IDX_SELECT_BTN     1

const uint8_t menu_pins[NUM_MENU_BTNS] = { PIN_BTN_MENU, PIN_BTN_SELECT };

int           menu_state[NUM_MENU_BTNS]      = { HIGH, HIGH };
uint8_t       menu_count[NUM_MENU_BTNS]      = { 0, 0 };
unsigned long menu_press_ms[NUM_MENU_BTNS]   = { 0, 0 };
bool          menu_long_fired[NUM_MENU_BTNS] = { false, false };

enum MenuEvent { MENU_NONE, MENU_SHORT, MENU_LONG };


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                    CONFIGURAZIONE RUNTIME (menu)
   ==============================✌(◕‿-)✌=========================== */

bool     cfg_ble_on      = true;
bool     cfg_ring_on     = true;
uint8_t  cfg_rf_power    = 4;     // 0, 4, 8 dBm
uint8_t  cfg_brightness  = 60;    // 0..255
bool     cfg_invert_x    = true;  //false
bool     cfg_invert_y    = true;  //true

bool ring_is_cleared = false;


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                    ANELLO LED - EFFETTI RANDOMICI
   ==============================✌(◕‿-)✌=========================== */

Adafruit_NeoPixel ring(LED_COUNT, PIN_LED_RING, NEO_GRB + NEO_KHZ800);

#define EFFECT_DURATION_MS  8000
#define EFFECT_COUNT        8

static uint8_t       current_effect   = 0;
static unsigned long effect_start_ms  = 0;
static bool          was_connected    = false;
static uint8_t       breathe_phase    = 0;


/* -------------------- Cursore joystick -------------------- */

static float joy_cursor_pos    = 0.0f;
static float joy_cursor_target = 0.0f;
static float joy_magnitude     = 0.0f;

#define JOY_CURSOR_SMOOTHING   0.25f
#define JOY_CURSOR_GLOW        3.0f
#define JOY_CURSOR_DEADZONE    0.12f
#define JOY_CURSOR_BRIGHTNESS  230


/* -------------------- Esplosioni pulsanti -------------------- */

#define EXPLOSION_DURATION_MS   500
#define EXPLOSION_MAX_RADIUS    7.0f
#define EXPLOSION_SIGMA         0.9f
#define EXPLOSION_INTENSITY     255

static const float EXPLOSION_ORIGIN[NUM_BUTTONS] =
{
  0.0f, 4.0f, 8.0f, 12.0f,
  2.0f                       // pulsante joystick
};

static const uint8_t EXPLOSION_COLOR[NUM_BUTTONS][3] =
{
  {255,  50,   0},
  { 40, 255,  40},
  { 40,  80, 255},
  {255, 220,  40},
  {200,  60, 255}            // pulsante joystick (viola)
};

static unsigned long explosion_start[NUM_BUTTONS]  = { 0, 0, 0, 0, 0 };
static bool          explosion_active[NUM_BUTTONS] = { false, false, false, false, false };


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                        DISPLAY OLED SSD1306
   ==============================✌(◕‿-)✌=========================== */

Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET);

#define BLE_NAME            "Vectrex BLE"
#define MENU_TIMEOUT_MS     15000

/* ============================┌∩┐(◣_◢)┌∩┐=========================
                            SPLASH SCORREVOLE
   ==============================✌(◕‿-)✌=========================== */
#define SPLASH_TEXT         "S-JOY PAD X32 By MV & SH ver 2.5.2"
#define SPLASH_STEP_MS      10
#define SPLASH_TEXT_SIZE    2
#define SPLASH_CHAR_W       12
#define SPLASH_CHAR_H       16
#define SPLASH_PIXELS_STEP  2
#define SPLASH_Y_OFFSET     4


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                          SCREENSAVER PAC-MAN
   ==============================✌(◕‿-)✌=========================== */
#define IDLE_TIMEOUT_MS     120000UL    // 120000UL = 120 sec = 2 minuti, 240000UL = 240 sec = 4 minuti
#define SAVER_FRAME_MS      60
#define SAVER_SPEED         2
#define SAVER_CYCLE         192
#define SAVER_HALF          (SAVER_CYCLE / 2)
#define SAVER_GHOST_GAP     44

static unsigned long last_activity_ms = 0;
static unsigned long saver_last_frame = 0;
static int           saver_frame      = 0;


enum Screen {
  SCR_SPLASH, SCR_BLE_NAME, SCR_MENU, SCR_SCREENSAVER,
  SCR_PONG, SCR_RACER, SCR_DOOM, SCR_PAC3D
};

static Screen         current_screen   = SCR_SPLASH;
static unsigned long  screen_start_ms  = 0;
static unsigned long  menu_activity_ms = 0;
static int            menu_cursor      = 0;

static int            splash_x         = OLED_WIDTH;
static unsigned long  splash_last_step = 0;


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                                MENU ITEMS
   ==============================✌(◕‿-)✌=========================== */
#define MENU_ITEMS 11
static const char* const menu_labels[MENU_ITEMS] =
{
  "Bluetooth",     // 0
  "Ring RGB",      // 1
  "RF Power",      // 2
  "Brightness",    // 3
  "Invert X",      // 4
  "Invert Y",      // 5
  "Play Pong",     // 6
  "Play Racer",    // 7
  "Play Doom",     // 8
  "Play Pac3D",    // 9
  "Reset"          // 10
};

/* ============================┌∩┐(◣_◢)┌∩┐=========================
                            Helper: HSV -> RGB 
   ==============================✌(◕‿-)✌=========================== */
static void hsv_to_rgb(uint8_t hue, uint8_t sat, uint8_t val,
                       uint8_t *r, uint8_t *g, uint8_t *b)
{
  uint8_t region    = hue / 43;
  uint8_t remainder = (hue - region * 43) * 6;
  uint8_t p = (uint8_t)((val * (255 - sat)) >> 8);
  uint8_t q = (uint8_t)((val * (255 - ((sat * remainder) >> 8))) >> 8);
  uint8_t t = (uint8_t)((val * (255 - ((sat * (255 - remainder)) >> 8))) >> 8);
  switch (region)
  {
    case 0:  *r = val; *g = t;   *b = p;   break;
    case 1:  *r = q;   *g = val; *b = p;   break;
    case 2:  *r = p;   *g = val; *b = t;   break;
    case 3:  *r = p;   *g = q;   *b = val; break;
    case 4:  *r = t;   *g = p;   *b = val; break;
    default: *r = val; *g = p;   *b = q;   break;
  }
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                  DISPLAY: SPLASH SCORREVOLE / BLE / MENU 
   ==============================✌(◕‿-)✌=========================== */

void display_draw_splash_step()
{
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(SPLASH_TEXT_SIZE);
  display.setTextWrap(false);
  display.setCursor(splash_x,
                    (OLED_HEIGHT - SPLASH_CHAR_H) / 2 + SPLASH_Y_OFFSET);
  display.print(SPLASH_TEXT);
  display.display();
}

void display_show_ble_name()
{
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 2);
  display.println("Bluetooth name:");
  display.setTextSize(2);
  display.setCursor(0, 16);
  display.println(BLE_NAME);
  display.display();
}

void menu_get_value_str(int idx, char* buf, size_t n)
{
  switch (idx)
  {
    case 0:  snprintf(buf, n, "%s",     cfg_ble_on     ? "ON"  : "OFF"); break;
    case 1:  snprintf(buf, n, "%s",     cfg_ring_on    ? "ON"  : "OFF"); break;
    case 2:  snprintf(buf, n, "%d dBm", cfg_rf_power);                   break;
    case 3:  snprintf(buf, n, "%d",     cfg_brightness);                 break;
    case 4:  snprintf(buf, n, "%s",     cfg_invert_x   ? "YES" : "NO");  break;
    case 5:  snprintf(buf, n, "%s",     cfg_invert_y   ? "YES" : "NO");  break;
    case 6:  snprintf(buf, n, "PRESS OK");                               break;
    case 7:  snprintf(buf, n, "PRESS OK");                               break;
    case 8:  snprintf(buf, n, "PRESS OK");                               break;
    case 9:  snprintf(buf, n, "PRESS OK");                               break;
    case 10: snprintf(buf, n, "PRESS OK");                               break;
    default: buf[0] = '\0'; break;
  }
}

void display_show_menu()
{
  display.clearDisplay();
  display.setTextSize(1);

  const int items_per_page = 4;
  int first = 0;
  if (menu_cursor >= items_per_page)
    first = menu_cursor - items_per_page + 1;

  for (int row = 0; row < items_per_page; row++)
  {
    int idx = first + row;
    if (idx >= MENU_ITEMS) break;

    int y = row * 8;
    bool active = (idx == menu_cursor);

    if (active)
    {
      display.fillRect(0, y, OLED_WIDTH, 8, SSD1306_WHITE);
      display.setTextColor(SSD1306_BLACK);
    }
    else
    {
      display.setTextColor(SSD1306_WHITE);
    }

    char val[12];
    menu_get_value_str(idx, val, sizeof(val));

    display.setCursor(2, y);
    display.print(menu_labels[idx]);

    int val_w = strlen(val) * 6;
    display.setCursor(OLED_WIDTH - val_w - 2, y);
    display.print(val);
  }

  display.display();
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                    SCREENSAVER: PAC-MAN E FANTASMA
   ==============================✌(◕‿-)✌=========================== */

void draw_pacman(int x, int y, int mouth_phase, bool facing_right)
{
  const int cx = x + 6;
  const int cy = y + 6;
  const int r  = 6;

  display.fillCircle(cx, cy, r, SSD1306_WHITE);

  int mouth_open = 0;
  if      (mouth_phase == 1) mouth_open = 3;
  else if (mouth_phase == 2) mouth_open = 5;

  if (mouth_open > 0)
  {
    if (facing_right)
      display.fillTriangle(cx, cy,
                           cx + r + 2, cy - mouth_open,
                           cx + r + 2, cy + mouth_open,
                           SSD1306_BLACK);
    else
      display.fillTriangle(cx, cy,
                           cx - r - 2, cy - mouth_open,
                           cx - r - 2, cy + mouth_open,
                           SSD1306_BLACK);
  }
}

void draw_ghost(int x, int y)
{
  display.fillCircle(x + 6, y + 6, 6, SSD1306_WHITE);
  display.fillRect(x, y + 6, 12, 8, SSD1306_WHITE);
  display.fillTriangle(x + 1, y + 14, x + 4,  y + 14, x + 2,  y + 11, SSD1306_BLACK);
  display.fillTriangle(x + 4, y + 14, x + 8,  y + 14, x + 6,  y + 11, SSD1306_BLACK);
  display.fillTriangle(x + 8, y + 14, x + 11, y + 14, x + 10, y + 11, SSD1306_BLACK);
  display.fillCircle(x + 3, y + 5, 2, SSD1306_BLACK);
  display.fillCircle(x + 9, y + 5, 2, SSD1306_BLACK);
}

/* ============================┌∩┐(◣_◢)┌∩┐=========================
                    SCREENSAVER: SUONI (WAKA + SIRENA)
   ==============================✌(◕‿-)✌=========================== */

#define SAVER_NUM_DOTS   9    // pallini ogni 12px a partire da x=20

// Suoni dello screensaver: false = muto, true = waka-waka + sirena
#define SAVER_SOUND_ENABLED  false

static int           saver_sfx_last_eaten    = -1;
static uint8_t       saver_sfx_waka_phase    = 0;
static uint8_t       saver_sfx_siren_phase   = 0;
static unsigned long saver_sfx_last_siren_ms = 0;
static bool          saver_sfx_in_phase_b    = false;

void saver_sfx_reset()
{
  saver_sfx_last_eaten    = -1;
  saver_sfx_waka_phase    = 0;
  saver_sfx_siren_phase   = 0;
  saver_sfx_last_siren_ms = 0;
  saver_sfx_in_phase_b    = false;
  noTone(PIN_BUZZER);
}

void saver_sfx_update(int f, float pacman_x)
{
  unsigned long now = millis();

  if (f < SAVER_HALF)
  {
    // Nuovo ciclo: entrando in fase A resetta il waka
    if (saver_sfx_in_phase_b)
    {
      saver_sfx_in_phase_b  = false;
      saver_sfx_last_eaten  = -1;
      saver_sfx_waka_phase  = 0;
      saver_sfx_siren_phase = 0;
    }

    // Il pallino sparisce quando pacman_x >= dx - 12  ->  x = 8, 20, 32, ...
    int eaten = -1;
    for (int i = 0; i < SAVER_NUM_DOTS; i++)
    {
      int eat_x = 8 + i * 12;
      if (pacman_x >= eat_x) eaten = i;
      else break;
    }

    if (eaten > saver_sfx_last_eaten)
    {
      saver_sfx_last_eaten = eaten;
      // Waka-waka: due toni alternati tra un pallino e il successivo
      uint16_t freq = (saver_sfx_waka_phase & 1) ? 500 : 700;
      saver_sfx_waka_phase++;
      tone(PIN_BUZZER, freq, 45);
    }
  }
  else
  {
    // Fase B: sirena classica (due toni alternati ogni 150 ms)
    if (!saver_sfx_in_phase_b)
    {
      saver_sfx_in_phase_b    = true;
      saver_sfx_last_siren_ms = now;
      saver_sfx_siren_phase   = 0;
    }

    if (now - saver_sfx_last_siren_ms >= 150)
    {
      saver_sfx_last_siren_ms = now;
      uint16_t freq = (saver_sfx_siren_phase & 1) ? 320 : 480;
      saver_sfx_siren_phase++;
      tone(PIN_BUZZER, freq, 150);
    }
  }
}

void display_draw_screensaver()
{
  display.clearDisplay();

  const int SPRITE_Y = 11;
  int f = saver_frame % SAVER_CYCLE;

  int  pacman_x, ghost_x;
  bool facing_right;

  if (f < SAVER_HALF)
  {
    pacman_x     = -16 + f * SAVER_SPEED;
    ghost_x      = pacman_x - SAVER_GHOST_GAP;
    facing_right = true;
  }
  else
  {
    int k = f - SAVER_HALF;
    ghost_x      = 128 - k * SAVER_SPEED;
    pacman_x     = ghost_x + SAVER_GHOST_GAP;
    facing_right = false;
  }

  int m = (saver_frame / 2) % 4;
  int mouth_phase = (m == 3) ? 1 : m;

  if (f < SAVER_HALF)
  {
    for (int dx = 20; dx < 128; dx += 12)
      if (pacman_x + 12 < dx)
        display.fillRect(dx, SPRITE_Y + 5, 2, 2, SSD1306_WHITE);
  }

  if (ghost_x > -14 && ghost_x < 128)
    draw_ghost(ghost_x, SPRITE_Y);

  if (pacman_x > -14 && pacman_x < 128)
    draw_pacman(pacman_x, SPRITE_Y, mouth_phase, facing_right);

  // Suoni dello screensaver (disattivabili con SAVER_SOUND_ENABLED)
#if SAVER_SOUND_ENABLED
  saver_sfx_update(f, (float)pacman_x);
#endif

  display.display();
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                    ANELLO LED - EFFETTI RANDOMICI
   ==============================✌(◕‿-)✌=========================== */
static void effect_rainbow(unsigned long t)
{
  uint8_t offset = (uint8_t)(t / 15);
  for (int i = 0; i < LED_COUNT; i++)
  {
    uint8_t hue = (uint8_t)(offset + (i * 256 / LED_COUNT));
    uint8_t r, g, b;
    hsv_to_rgb(hue, 255, 200, &r, &g, &b);
    ring.setPixelColor(i, ring.Color(r, g, b));
  }
}

static void effect_candle(unsigned long t)
{
  float p = t * 0.001f;
  for (int i = 0; i < LED_COUNT; i++)
  {
    float n = sinf(p * 3.1f  + i * 1.7f) * 0.5f
            + sinf(p * 7.3f  + i * 0.9f) * 0.3f
            + sinf(p * 13.7f + i * 2.3f) * 0.2f;
    n = (n + 1.0f) * 0.5f;
    if (n < 0.0f) n = 0.0f;
    if (n > 1.0f) n = 1.0f;
    uint8_t r = 170 + (uint8_t)(70 * n);
    uint8_t g =  50 + (uint8_t)(80 * n);
    uint8_t b =   3 + (uint8_t)(15 * n);
    ring.setPixelColor(i, ring.Color(r, g, b));
  }
}

static void effect_float(unsigned long t)
{
  float center = fmodf(t * 0.02f, (float)LED_COUNT);
  for (int i = 0; i < LED_COUNT; i++)
  {
    float d = (float)i - center;
    while (d >  LED_COUNT / 2.0f) d -= LED_COUNT;
    while (d < -LED_COUNT / 2.0f) d += LED_COUNT;
    float v = expf(-(d * d) / 4.0f);
    uint8_t r = (uint8_t)(  5 +  45 * v);
    uint8_t g = (uint8_t)( 10 + 130 * v);
    uint8_t b = (uint8_t)( 60 + 175 * v);
    ring.setPixelColor(i, ring.Color(r, g, b));
  }
}

static void effect_pulse(unsigned long t)
{
  float   p   = (sinf(t * 0.003f) + 1.0f) * 0.5f;
  uint8_t hue = (uint8_t)(t / 40);
  uint8_t r, g, b;
  hsv_to_rgb(hue, 255, (uint8_t)(p * 220), &r, &g, &b);
  uint32_t c = ring.Color(r, g, b);
  for (int i = 0; i < LED_COUNT; i++) ring.setPixelColor(i, c);
}

static void effect_comet(unsigned long t)
{
  int head = (int)((t / 40) % LED_COUNT);
  for (int i = 0; i < LED_COUNT; i++)
  {
    int d = (head - i + LED_COUNT) % LED_COUNT;
    if (d < 5)
    {
      uint8_t v = (uint8_t)(255 - d * 50);
      ring.setPixelColor(i, ring.Color(v, v / 2, 0));
    }
    else
      ring.setPixelColor(i, ring.Color(0, 0, 0));
  }
}

static void effect_twinkle(unsigned long t)
{
  static uint8_t vals[LED_COUNT] = {0};
  static unsigned long last = 0;
  if (t - last > 25)
  {
    for (int i = 0; i < LED_COUNT; i++)
    {
      if (vals[i] > 10) vals[i] -= 10;
      else
      {
        vals[i] = 0;
        if (random(0, 8) == 0) vals[i] = (uint8_t)random(180, 256);
      }
    }
    last = t;
  }
  for (int i = 0; i < LED_COUNT; i++)
  {
    uint8_t v = vals[i];
    ring.setPixelColor(i, ring.Color(v, v, v));
  }
}

static void effect_wave(unsigned long t)
{
  for (int i = 0; i < LED_COUNT; i++)
  {
    float v = (sinf(i * 0.6f + t * 0.005f) + 1.0f) * 0.5f;
    uint8_t r = (uint8_t)(255 * v);
    uint8_t g = (uint8_t)( 60 * v);
    uint8_t b = (uint8_t)(255 * (1.0f - v));
    ring.setPixelColor(i, ring.Color(r, g, b));
  }
}

static void effect_chase(unsigned long t)
{
  int pos = (int)((t / 60) % LED_COUNT);
  for (int i = 0; i < LED_COUNT; i++)
  {
    int seg = (i - pos + LED_COUNT) % LED_COUNT;
    ring.setPixelColor(i,
      (seg < LED_COUNT / 2) ? ring.Color(255, 0, 0)
                            : ring.Color(0, 0, 255));
  }
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                         OVERLAY: CURSORE JOYSTICK 
   ==============================✌(◕‿-)✌=========================== */
void update_joy_cursor_state(int8_t jx, int8_t jy)
{
  float fx = (float)jx / 127.0f;
  float fy = (float)jy / 127.0f;
  float mag = sqrtf(fx * fx + fy * fy);
  if (mag > 1.0f) mag = 1.0f;
  if (mag < JOY_CURSOR_DEADZONE) { joy_magnitude = 0.0f; return; }
  float angle      = atan2f(fy, fx);
  float ring_angle = angle + (PI / 2.0f);
  float ring_pos = (ring_angle / (2.0f * PI)) * (float)LED_COUNT;
  while (ring_pos < 0)          ring_pos += LED_COUNT;
  while (ring_pos >= LED_COUNT) ring_pos -= LED_COUNT;
  joy_cursor_target = ring_pos;
  joy_magnitude     = mag;
}

void overlay_joy_cursor()
{
  if (joy_magnitude < 0.05f) return;
  float diff = joy_cursor_target - joy_cursor_pos;
  if (diff >  LED_COUNT / 2.0f) diff -= LED_COUNT;
  if (diff < -LED_COUNT / 2.0f) diff += LED_COUNT;
  joy_cursor_pos += diff * JOY_CURSOR_SMOOTHING;
  while (joy_cursor_pos < 0)          joy_cursor_pos += LED_COUNT;
  while (joy_cursor_pos >= LED_COUNT) joy_cursor_pos -= LED_COUNT;
  for (int i = 0; i < LED_COUNT; i++)
  {
    float d = (float)i - joy_cursor_pos;
    while (d >  LED_COUNT / 2.0f) d -= LED_COUNT;
    while (d < -LED_COUNT / 2.0f) d += LED_COUNT;
    float ad = fabsf(d);
    if (ad > JOY_CURSOR_GLOW) continue;
    float fade = 1.0f - (ad / (JOY_CURSOR_GLOW + 1.0f));
    uint8_t add = (uint8_t)((float)JOY_CURSOR_BRIGHTNESS * fade * joy_magnitude);
    uint32_t c = ring.getPixelColor(i);
    int r = (int)((c >> 16) & 0xFF) + add;
    int g = (int)((c >>  8) & 0xFF) + add;
    int b = (int)( c        & 0xFF) + add;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    ring.setPixelColor(i, ring.Color((uint8_t)r, (uint8_t)g, (uint8_t)b));
  }
}

/* ============================┌∩┐(◣_◢)┌∩┐=========================
                       OVERLAY: ESPLOSIONI PULSANTI
   ==============================✌(◕‿-)✌=========================== */
void trigger_explosion(uint8_t b)
{
  if (b >= NUM_BUTTONS) return;
  explosion_start[b]  = millis();
  explosion_active[b] = true;
}

void overlay_explosions()
{
  unsigned long now = millis();
  for (int b = 0; b < NUM_BUTTONS; b++)
  {
    if (!explosion_active[b]) continue;
    unsigned long elapsed = now - explosion_start[b];
    if (elapsed >= EXPLOSION_DURATION_MS) { explosion_active[b] = false; continue; }
    float p         = (float)elapsed / (float)EXPLOSION_DURATION_MS;
    float wave_pos  = p * EXPLOSION_MAX_RADIUS;
    float envelope  = 1.0f - p;
    envelope *= sqrtf(envelope);
    float sigma_eff = EXPLOSION_SIGMA + p * 1.2f;
    float inv_2sig2 = 1.0f / (2.0f * sigma_eff * sigma_eff);
    for (int i = 0; i < LED_COUNT; i++)
    {
      float d = (float)i - EXPLOSION_ORIGIN[b];
      while (d >  LED_COUNT / 2.0f) d -= LED_COUNT;
      while (d < -LED_COUNT / 2.0f) d += LED_COUNT;
      d = fabsf(d);
      float diff = d - wave_pos;
      float g    = expf(-(diff * diff) * inv_2sig2);
      float add_f = (float)EXPLOSION_INTENSITY * g * envelope;
      if (add_f < 1.0f) continue;
      uint8_t add = (uint8_t)add_f;
      int ar = (add * EXPLOSION_COLOR[b][0]) / 255;
      int ag = (add * EXPLOSION_COLOR[b][1]) / 255;
      int ab = (add * EXPLOSION_COLOR[b][2]) / 255;
      uint32_t c = ring.getPixelColor(i);
      int r = (int)((c >> 16) & 0xFF) + ar;
      int gg = (int)((c >>  8) & 0xFF) + ag;
      int bb = (int)( c        & 0xFF) + ab;
      if (r > 255) r = 255;
      if (gg > 255) gg = 255;
      if (bb > 255) bb = 255;
      ring.setPixelColor(i, ring.Color((uint8_t)r, (uint8_t)gg, (uint8_t)bb));
    }
  }
}

/* ============================┌∩┐(◣_◢)┌∩┐=========================
                        AGGIORNAMENTO ANELLO LED
   ==============================✌(◕‿-)✌=========================== */
void update_led_ring(bool connected)
{
  if (!cfg_ring_on)
  {
    if (!ring_is_cleared)
    {
      for (int i = 0; i < LED_COUNT; i++) ring.setPixelColor(i, 0);
      ring.show();
      ring_is_cleared = true;
    }
    return;
  }
  ring_is_cleared = false;

  if (!connected)
  {
    was_connected = false;
    breathe_phase += 2;
    float tt = (sinf(breathe_phase * 0.0245f) + 1.0f) * 0.5f;
    uint8_t b = (uint8_t)(5 + (90 - 5) * tt);
    uint32_t c = ring.Color(0, 0, b);
    for (int i = 0; i < LED_COUNT; i++) ring.setPixelColor(i, c);
    ring.show();
    return;
  }

  unsigned long now = millis();

  if (!was_connected)
  {
    was_connected   = true;
    current_effect  = (uint8_t)random(EFFECT_COUNT);
    effect_start_ms = now;
  }

  if (now - effect_start_ms >= EFFECT_DURATION_MS)
  {
    uint8_t new_eff;
    do { new_eff = (uint8_t)random(EFFECT_COUNT); }
    while (new_eff == current_effect && EFFECT_COUNT > 1);
    current_effect  = new_eff;
    effect_start_ms = now;
  }

  unsigned long t = now - effect_start_ms;

  switch (current_effect)
  {
    case 0: effect_rainbow(t); break;
    case 1: effect_candle(t);  break;
    case 2: effect_float(t);   break;
    case 3: effect_pulse(t);   break;
    case 4: effect_comet(t);   break;
    case 5: effect_twinkle(t); break;
    case 6: effect_wave(t);    break;
    default: effect_chase(t);  break;
  }

  overlay_joy_cursor();
  if (current_screen != SCR_MENU) overlay_explosions();
  ring.show();
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                               GIOCO: PONG
   ==============================✌(◕‿-)✌=========================== */
#define PONG_FRAME_MS       28
#define PONG_PADDLE_W       2
#define PONG_PADDLE_H       8
#define PONG_BALL_SIZE      2
#define PONG_PLAYER_X       0
#define PONG_CPU_X          (OLED_WIDTH - PONG_PADDLE_W)
#define PONG_PLAYER_SPEED   2

// Campo di gioco: top a N px (sotto il punteggio), fondo allo schermo.
// Aumenta PONG_FIELD_TOP per far scendere il gioco (piu' basso = piu' in basso).
#define PONG_FIELD_TOP      10
#define PONG_FIELD_BOTTOM   OLED_HEIGHT
#define PONG_FIELD_H        (PONG_FIELD_BOTTOM - PONG_FIELD_TOP)

static int           pong_player_y    = 12;
static int           pong_cpu_y       = 12;
static float         pong_ball_x      = 64.0f;
static float         pong_ball_y      = 16.0f;
static float         pong_ball_dx     = 1.0f;
static float         pong_ball_dy     = 0.6f;
static int           pong_score_p     = 0;
static int           pong_score_c     = 0;
static unsigned long pong_last_frame  = 0;

void pong_reset_ball(bool to_player)
{
  pong_ball_x  = OLED_WIDTH / 2.0f;
  pong_ball_y  = PONG_FIELD_TOP + (PONG_FIELD_H - PONG_BALL_SIZE) / 2.0f;
  pong_ball_dx = to_player ? -1.0f : 1.0f;
  pong_ball_dy = (random(0, 2) ? 1.0f : -1.0f) * 0.6f;
}

void pong_start()
{
  pong_player_y   = PONG_FIELD_TOP + (PONG_FIELD_H - PONG_PADDLE_H) / 2; //
  pong_cpu_y      = PONG_FIELD_TOP + (PONG_FIELD_H - PONG_PADDLE_H) / 2; // 
  pong_score_p    = 0;
  pong_score_c    = 0;
  pong_reset_ball(random(0, 2));
  pong_last_frame = millis();
  current_screen  = SCR_PONG;
}

void pong_draw()
{
  display.clearDisplay();

  display.fillRect(PONG_PLAYER_X, pong_player_y, PONG_PADDLE_W, PONG_PADDLE_H, SSD1306_WHITE);
  display.fillRect(PONG_CPU_X,    pong_cpu_y,    PONG_PADDLE_W, PONG_PADDLE_H, SSD1306_WHITE);
  display.fillRect((int)pong_ball_x, (int)pong_ball_y, PONG_BALL_SIZE, PONG_BALL_SIZE, SSD1306_WHITE);

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(OLED_WIDTH / 2 - 10, 0);
  display.print(pong_score_p);
  display.print("-");
  display.print(pong_score_c);
  display.display();
}

void pong_update(int8_t joy_y)
{
  if (joy_y < -20) pong_player_y -= PONG_PLAYER_SPEED;
  if (joy_y >  20) pong_player_y += PONG_PLAYER_SPEED;
  if (pong_player_y < PONG_FIELD_TOP) pong_player_y = PONG_FIELD_TOP;
  if (pong_player_y > PONG_FIELD_BOTTOM - PONG_PADDLE_H) pong_player_y = PONG_FIELD_BOTTOM - PONG_PADDLE_H;

  int cpu_c  = pong_cpu_y + PONG_PADDLE_H / 2;
  int ball_c = (int)pong_ball_y + PONG_BALL_SIZE / 2;
  if (ball_c < cpu_c - 1) pong_cpu_y -= 1;
  if (ball_c > cpu_c + 1) pong_cpu_y += 1;
  if (pong_cpu_y < PONG_FIELD_TOP) pong_cpu_y = PONG_FIELD_TOP;
  if (pong_cpu_y > PONG_FIELD_BOTTOM - PONG_PADDLE_H) pong_cpu_y = PONG_FIELD_BOTTOM - PONG_PADDLE_H;

  pong_ball_x += pong_ball_dx;
  pong_ball_y += pong_ball_dy;

  if (pong_ball_y < PONG_FIELD_TOP) { pong_ball_y = PONG_FIELD_TOP; pong_ball_dy = -pong_ball_dy; sfx_pong_wall(); }
  if (pong_ball_y > OLED_HEIGHT - PONG_BALL_SIZE) { pong_ball_y = OLED_HEIGHT - PONG_BALL_SIZE; pong_ball_dy = -pong_ball_dy; sfx_pong_wall(); }
  
  if (pong_ball_dx < 0 &&
      pong_ball_x <= PONG_PLAYER_X + PONG_PADDLE_W &&
      pong_ball_x + PONG_BALL_SIZE >= PONG_PLAYER_X)
  {
    if (pong_ball_y + PONG_BALL_SIZE >= pong_player_y &&
        pong_ball_y <= pong_player_y + PONG_PADDLE_H)
    {
      pong_ball_x  = PONG_PLAYER_X + PONG_PADDLE_W;
      pong_ball_dx = -pong_ball_dx;
      sfx_pong_paddle();
      float rel = (pong_ball_y + PONG_BALL_SIZE / 2.0f)
                - (pong_player_y + PONG_PADDLE_H / 2.0f);
      pong_ball_dy += rel * 0.12f;
      if (pong_ball_dy >  1.5f) pong_ball_dy =  1.5f;
      if (pong_ball_dy < -1.5f) pong_ball_dy = -1.5f;
    }
  }

  if (pong_ball_x + PONG_BALL_SIZE < 0) { pong_score_c++; pong_reset_ball(false); sfx_pong_score(); }

  if (pong_ball_dx > 0 &&
      pong_ball_x + PONG_BALL_SIZE >= PONG_CPU_X &&
      pong_ball_x <= PONG_CPU_X + PONG_PADDLE_W)
  {
    if (pong_ball_y + PONG_BALL_SIZE >= pong_cpu_y &&
        pong_ball_y <= pong_cpu_y + PONG_PADDLE_H)
    {
      pong_ball_x  = PONG_CPU_X - PONG_BALL_SIZE;
      pong_ball_dx = -pong_ball_dx;
      sfx_pong_paddle();
      float rel = (pong_ball_y + PONG_BALL_SIZE / 2.0f)
                - (pong_cpu_y + PONG_PADDLE_H / 2.0f);
      pong_ball_dy += rel * 0.12f;
      if (pong_ball_dy >  1.5f) pong_ball_dy =  1.5f;
      if (pong_ball_dy < -1.5f) pong_ball_dy = -1.5f;
    }
  }

  if (pong_ball_x > OLED_WIDTH) { pong_score_p++; pong_reset_ball(true); sfx_pong_score(); }
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                            GIOCO: RACER
   ==============================✌(◕‿-)✌=========================== */
#define RACER_FRAME_MS      35
#define RACER_CAR_W         7
#define RACER_CAR_H         6
#define RACER_OBST_W        7
#define RACER_OBST_H        5
#define RACER_NUM_OBST      4
#define RACER_ROAD_LEFT     4
#define RACER_ROAD_RIGHT    (OLED_WIDTH - 4)
#define RACER_CAR_SPEED     2
#define RACER_SCROLL_SPEED  1
#define RACER_OBST_SPEED    1
#define RACER_GAMEOVER_MS   2000

static int           racer_car_x       = 0;
static int           racer_obst_x[RACER_NUM_OBST];
static int           racer_obst_y[RACER_NUM_OBST];
static int           racer_road_offset = 0;
static int           racer_score       = 0;
static bool          racer_gameover    = false;
static unsigned long racer_gameover_ms = 0;
static unsigned long racer_last_frame  = 0;

void racer_spawn_obstacle(int i)
{
  racer_obst_x[i] = RACER_ROAD_LEFT
                  + random(0, RACER_ROAD_RIGHT - RACER_ROAD_LEFT - RACER_OBST_W + 1);
  racer_obst_y[i] = -RACER_OBST_H - random(0, 30);
}

void racer_start()
{
  racer_car_x       = (OLED_WIDTH - RACER_CAR_W) / 2;
  racer_road_offset = 0;
  racer_score       = 0;
  racer_gameover    = false;
  for (int i = 0; i < RACER_NUM_OBST; i++)
  {
    racer_spawn_obstacle(i);
    racer_obst_y[i] -= i * (OLED_HEIGHT / RACER_NUM_OBST);
  }
  racer_last_frame = millis();
  current_screen   = SCR_RACER;
}

void racer_draw()
{
  display.clearDisplay();
  display.drawFastVLine(RACER_ROAD_LEFT - 1, 0, OLED_HEIGHT, SSD1306_WHITE);
  display.drawFastVLine(RACER_ROAD_RIGHT,    0, OLED_HEIGHT, SSD1306_WHITE);

  int road_center = (RACER_ROAD_LEFT + RACER_ROAD_RIGHT) / 2;
  for (int y = 0; y < OLED_HEIGHT + 8; y += 8)
  {
    int yy = (y + racer_road_offset) % (OLED_HEIGHT + 8);
    int y_draw = yy - 4;
    if (y_draw >= 0 && y_draw < OLED_HEIGHT - 2)
      display.drawFastVLine(road_center, y_draw, 3, SSD1306_WHITE);
  }

  for (int i = 0; i < RACER_NUM_OBST; i++)
    if (racer_obst_y[i] > -RACER_OBST_H && racer_obst_y[i] < OLED_HEIGHT)
      display.fillRect(racer_obst_x[i], racer_obst_y[i], RACER_OBST_W, RACER_OBST_H, SSD1306_WHITE);

  int cx = racer_car_x;
  int cy = OLED_HEIGHT - RACER_CAR_H - 1;
  display.fillRect(cx, cy, RACER_CAR_W, RACER_CAR_H, SSD1306_WHITE);
  display.fillRect(cx + 1, cy + 1, RACER_CAR_W - 2, 2, SSD1306_BLACK);

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(2, 0);
  display.print(racer_score);

  if (racer_gameover)
  {
    display.fillRect(28, 11, 72, 11, SSD1306_BLACK);
    display.drawRect(28, 11, 72, 11, SSD1306_WHITE);
    display.setCursor(34, 13);
    display.print("GAME OVER");
  }
  display.display();
}

void racer_update(int8_t joy_x)
{
  if (racer_gameover)
  {
    if (millis() - racer_gameover_ms > RACER_GAMEOVER_MS)
    {
      current_screen   = SCR_MENU;
      menu_cursor      = 7;
      menu_activity_ms = millis();
      display_show_menu();
    }
    return;
  }

  if (joy_x < -20) racer_car_x -= RACER_CAR_SPEED;
  if (joy_x >  20) racer_car_x += RACER_CAR_SPEED;
  if (racer_car_x < RACER_ROAD_LEFT) racer_car_x = RACER_ROAD_LEFT;
  if (racer_car_x > RACER_ROAD_RIGHT - RACER_CAR_W) racer_car_x = RACER_ROAD_RIGHT - RACER_CAR_W;

  racer_road_offset = (racer_road_offset + RACER_SCROLL_SPEED) % 8;

  for (int i = 0; i < RACER_NUM_OBST; i++)
  {
    racer_obst_y[i] += RACER_OBST_SPEED;
    if (racer_obst_y[i] > OLED_HEIGHT)
    {
      racer_score++;
      racer_spawn_obstacle(i);
      sfx_racer_point();
      continue;
    }
    int car_x = racer_car_x;
    int car_y = OLED_HEIGHT - RACER_CAR_H - 1;
    if (car_x < racer_obst_x[i] + RACER_OBST_W &&
        car_x + RACER_CAR_W > racer_obst_x[i] &&
        car_y < racer_obst_y[i] + RACER_OBST_H &&
        car_y + RACER_CAR_H > racer_obst_y[i])
    {
      racer_gameover    = true;
      racer_gameover_ms = millis();
      sfx_racer_crash();
    }
  }
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                            GIOCO: DOOM
   ==============================✌(◕‿-)✌=========================== */
#define DOOM_FRAME_MS       50
#define DOOM_MAP_W          24
#define DOOM_MAP_H          24
#define DOOM_RAY_W          2
#define DOOM_NUM_RAYS       (OLED_WIDTH / DOOM_RAY_W)
#define DOOM_FOV            1.0472f
#define DOOM_MOVE_STEP      0.10f
#define DOOM_ROT_STEP       0.07f
#define DOOM_MAX_DIST       14.0f
#define DOOM_SHOOT_MS       100
#define DOOM_ENEMY_SPEED    0.02f
#define DOOM_LEVEL_DONE_MS  3000
#define DOOM_NUM_ENEMIES    4

static const uint8_t doom_map[DOOM_MAP_H][DOOM_MAP_W] = {
  {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,1,1,1,1,1,1,0,0,0,0,1,0,1,1,1,1,1,1,1,1,0,1},
  {1,0,1,0,0,0,0,1,0,0,0,0,0,0,1,0,0,0,0,0,0,1,0,1},
  {1,0,1,0,1,1,0,1,0,1,1,1,1,1,1,0,1,1,0,0,0,1,0,1},
  {1,0,1,0,1,0,0,0,0,1,0,0,0,0,0,0,1,0,0,1,0,1,0,1},
  {1,0,1,0,1,1,1,1,0,1,0,1,1,1,0,1,1,0,1,1,0,1,0,1},
  {1,0,1,0,0,0,0,1,0,0,0,1,0,0,0,0,0,0,1,0,0,1,0,1},
  {1,0,1,1,1,1,0,1,1,1,1,1,0,1,1,1,1,1,1,0,1,1,0,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,1,0,0,1},
  {1,1,1,1,1,1,1,1,0,1,1,1,0,1,0,1,1,1,1,1,1,0,1,1},
  {1,0,0,0,0,0,0,1,0,1,0,0,0,0,0,1,0,0,0,0,0,0,0,1},
  {1,0,1,1,1,1,0,1,0,1,1,1,1,1,1,1,0,1,1,1,1,1,0,1},
  {1,0,1,0,0,1,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,1,0,1},
  {1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,1},
  {1,0,1,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,1},
  {1,0,1,0,1,1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1,1,0,1},
  {1,0,1,0,0,0,0,0,0,1,0,1,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,1,1,1,1,1,1,0,1,0,1,0,1,1,1,1,1,1,1,1,1,0,1},
  {1,0,0,0,0,0,0,1,0,0,0,1,0,1,0,0,0,0,0,0,0,0,0,1},
  {1,1,1,1,1,1,0,1,1,1,1,1,0,1,0,1,1,1,1,1,1,1,0,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,0,1,0,1,0,0,0,0,0,0,0,1},
  {1,0,1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,1,1,1,1,1,2,1},
  {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
};

static const uint16_t demon_dog_16x16[16] = {
  0b0000011000000000, 0b0000110000000000, 0b0001111000000000,
  0b0011111100000000, 0b0010010010000000, 0b0011111110000000,
  0b0111111111000000, 0b1111111111100000, 0b1111111111100000,
  0b1111111111110000, 0b1111111111110000, 0b1101101101100000,
  0b1101101101100000, 0b1101101101100000, 0b1111111111110000,
  0b0000000000000000,
};

static const uint16_t portal_16x16[16] = {
  0b0000000000000000, 0b0000001111000000, 0b0000110000110000,
  0b0001000000001000, 0b0010000000000100, 0b0010000000000100,
  0b0100000000000010, 0b0100000000000010, 0b0100000000000010,
  0b0100000000000010, 0b0010000000000100, 0b0010000000000100,
  0b0001000000001000, 0b0000110000110000, 0b0000001111000000,
  0b0000000000000000,
};

static float         doom_px = 1.5f;
static float         doom_py = 1.5f;
static float         doom_pa = 0.0f;
static uint16_t      doom_zbuf[DOOM_NUM_RAYS];
static unsigned long doom_last_frame = 0;
static unsigned long doom_shoot_ms   = 0;

static float doom_enemy_x[DOOM_NUM_ENEMIES] = {5.5f, 12.5f, 18.5f, 13.5f};
static float doom_enemy_y[DOOM_NUM_ENEMIES] = {5.5f,  3.5f, 15.5f, 13.5f};
static bool  doom_enemy_alive[DOOM_NUM_ENEMIES] = {true, true, true, true};

static const float DOOM_EXIT_X = 22.5f;
static const float DOOM_EXIT_Y = 22.5f;

static bool          doom_level_done = false;
static unsigned long doom_done_ms    = 0;

void doom_start()
{
  doom_px = 1.5f;
  doom_py = 1.5f;
  doom_pa = 0.0f;
  doom_shoot_ms = 0;
  doom_level_done = false;
  for (int i = 0; i < DOOM_NUM_ENEMIES; i++) doom_enemy_alive[i] = true;
  doom_last_frame = millis();
  current_screen = SCR_DOOM;
}

void doom_draw_sprite(float wx, float wy, const uint16_t *bmp, int bmp_w, int bmp_h)
{
  float rel_x = wx - doom_px;
  float rel_y = wy - doom_py;
  float dir_x   = cosf(doom_pa);
  float dir_y   = sinf(doom_pa);
  float plane_x = -dir_y * tanf(DOOM_FOV / 2.0f);
  float plane_y =  dir_x * tanf(DOOM_FOV / 2.0f);
  float inv_det = 1.0f / (plane_x * dir_y - dir_x * plane_y);
  float transform_x = inv_det * (dir_y * rel_x - dir_x * rel_y);
  float transform_y = inv_det * (-plane_y * rel_x + plane_x * rel_y);
  if (transform_y <= 0.2f) return;
  int sprite_screen_x = (int)((OLED_WIDTH / 2) * (1 + transform_x / transform_y));
  int sprite_h = abs((int)(OLED_HEIGHT / transform_y));
  int sprite_w = sprite_h;
  if (sprite_h < 1) return;
  int draw_start_y = -sprite_h / 2 + OLED_HEIGHT / 2;
  int draw_end_y   =  sprite_h / 2 + OLED_HEIGHT / 2;
  if (draw_start_y < 0) draw_start_y = 0;
  if (draw_end_y > OLED_HEIGHT) draw_end_y = OLED_HEIGHT;
  int draw_start_x = -sprite_w / 2 + sprite_screen_x;
  int draw_end_x   =  sprite_w / 2 + sprite_screen_x;
  if (draw_start_x < 0) draw_start_x = 0;
  if (draw_end_x > OLED_WIDTH) draw_end_x = OLED_WIDTH;

  for (int stripe = draw_start_x; stripe < draw_end_x; stripe++)
  {
    int ray_idx = stripe / DOOM_RAY_W;
    if (ray_idx < 0 || ray_idx >= DOOM_NUM_RAYS) continue;
    if (doom_zbuf[ray_idx] > 0 && transform_y > (doom_zbuf[ray_idx] / 64.0f)) continue;
    int tex_x = (int)(256 * (stripe - (-sprite_w / 2 + sprite_screen_x))
                      * bmp_w / sprite_w) / 256;
    if (tex_x < 0 || tex_x >= bmp_w) continue;
    for (int y = draw_start_y; y < draw_end_y; y++)
    {
      int d = y * 256 - OLED_HEIGHT * 128 + sprite_h * 128;
      int tex_y = ((d * bmp_h) / sprite_h) / 256;
      if (tex_y < 0 || tex_y >= bmp_h) continue;
      if (bmp[tex_y] & (1 << (bmp_w - 1 - tex_x)))
        display.drawPixel(stripe, y, SSD1306_WHITE);
    }
  }
}

void doom_draw()
{
  display.clearDisplay();
  float dir_x   = cosf(doom_pa);
  float dir_y   = sinf(doom_pa);
  float plane_x = -dir_y * tanf(DOOM_FOV / 2.0f);
  float plane_y =  dir_x * tanf(DOOM_FOV / 2.0f);

  for (int i = 0; i < DOOM_NUM_RAYS; i++)
  {
    float cam_x = 2.0f * i / (float)DOOM_NUM_RAYS - 1.0f;
    float ray_dir_x = dir_x + plane_x * cam_x;
    float ray_dir_y = dir_y + plane_y * cam_x;
    int map_x = (int)doom_px;
    int map_y = (int)doom_py;
    float delta_x = (ray_dir_x == 0) ? 1e30f : fabsf(1.0f / ray_dir_x);
    float delta_y = (ray_dir_y == 0) ? 1e30f : fabsf(1.0f / ray_dir_y);
    int   step_x, step_y;
    float side_dist_x, side_dist_y;
    if (ray_dir_x < 0) { step_x = -1; side_dist_x = (doom_px - map_x) * delta_x; }
    else               { step_x =  1; side_dist_x = (map_x + 1.0f - doom_px) * delta_x; }
    if (ray_dir_y < 0) { step_y = -1; side_dist_y = (doom_py - map_y) * delta_y; }
    else               { step_y =  1; side_dist_y = (map_y + 1.0f - doom_py) * delta_y; }

    bool hit = false;
    int  side = 0;
    int  guard = 0;
    while (!hit && guard++ < 96)
    {
      if (side_dist_x < side_dist_y) { side_dist_x += delta_x; map_x += step_x; side = 0; }
      else                            { side_dist_y += delta_y; map_y += step_y; side = 1; }
      if (map_x < 0 || map_x >= DOOM_MAP_W || map_y < 0 || map_y >= DOOM_MAP_H) break;
      if (doom_map[map_y][map_x] == 1) hit = true;
    }

    float perp_dist;
    if (side == 0) perp_dist = side_dist_x - delta_x;
    else           perp_dist = side_dist_y - delta_y;
    if (perp_dist < 0.15f) perp_dist = 0.15f;
    uint16_t zdepth = (uint16_t)(perp_dist * 64.0f);
    if (zdepth > 65000) zdepth = 65000;
    doom_zbuf[i] = zdepth;
    if (perp_dist > DOOM_MAX_DIST) continue;
    int col_h = (int)(OLED_HEIGHT / perp_dist);
    if (col_h > OLED_HEIGHT) col_h = OLED_HEIGHT;
    if (col_h < 1) col_h = 1;
    int y0 = (OLED_HEIGHT - col_h) / 2;
    int px = i * DOOM_RAY_W;
    display.drawFastVLine(px, y0, col_h, SSD1306_WHITE);
    if (DOOM_RAY_W > 1) display.drawFastVLine(px + 1, y0, col_h, SSD1306_WHITE);
  }

  if (!doom_level_done)
    doom_draw_sprite(DOOM_EXIT_X, DOOM_EXIT_Y, portal_16x16, 16, 16);
  for (int e = 0; e < DOOM_NUM_ENEMIES; e++)
    if (doom_enemy_alive[e])
      doom_draw_sprite(doom_enemy_x[e], doom_enemy_y[e], demon_dog_16x16, 16, 16);

  display.drawPixel(OLED_WIDTH / 2,     OLED_HEIGHT / 2,     SSD1306_WHITE);
  display.drawPixel(OLED_WIDTH / 2 - 2, OLED_HEIGHT / 2,     SSD1306_WHITE);
  display.drawPixel(OLED_WIDTH / 2 + 2, OLED_HEIGHT / 2,     SSD1306_WHITE);
  display.drawPixel(OLED_WIDTH / 2,     OLED_HEIGHT / 2 - 2, SSD1306_WHITE);
  display.drawPixel(OLED_WIDTH / 2,     OLED_HEIGHT / 2 + 2, SSD1306_WHITE);

  if (doom_shoot_ms > 0 && (millis() - doom_shoot_ms) < DOOM_SHOOT_MS)
  {
    display.drawFastVLine(OLED_WIDTH / 2 - 1, 0, OLED_HEIGHT, SSD1306_WHITE);
    display.drawFastVLine(OLED_WIDTH / 2,     0, OLED_HEIGHT, SSD1306_WHITE);
    display.drawFastVLine(OLED_WIDTH / 2 + 1, 0, OLED_HEIGHT, SSD1306_WHITE);
  }

  if (doom_level_done)
  {
    display.fillRect(2, 11, 124, 11, SSD1306_BLACK);
    display.drawRect(2, 11, 124, 11, SSD1306_WHITE);
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(10, 13);
    display.print("LIVELLO COMPLETATO");
  }
  display.display();
}

void doom_update(int8_t joy_x, int8_t joy_y)
{
  if (doom_level_done)
  {
    if (millis() - doom_done_ms > DOOM_LEVEL_DONE_MS)
    {
      current_screen   = SCR_MENU;
      menu_cursor      = 8;
      menu_activity_ms = millis();
      display_show_menu();
    }
    return;
  }

  if (joy_x < -20) doom_pa -= DOOM_ROT_STEP;
  if (joy_x >  20) doom_pa += DOOM_ROT_STEP;

  float move = 0.0f;
  if (joy_y < -20) move =  DOOM_MOVE_STEP;
  if (joy_y >  20) move = -DOOM_MOVE_STEP;

  if (move != 0.0f)
  {
    float nx = doom_px + cosf(doom_pa) * move;
    float ny = doom_py + sinf(doom_pa) * move;
    int cur_gy = (int)doom_py;
    int gx = (int)nx;
    if (gx >= 0 && gx < DOOM_MAP_W && cur_gy >= 0 && cur_gy < DOOM_MAP_H &&
        doom_map[cur_gy][gx] != 1) doom_px = nx;
    int cur_gx = (int)doom_px;
    int gy = (int)ny;
    if (gy >= 0 && gy < DOOM_MAP_H && cur_gx >= 0 && cur_gx < DOOM_MAP_W &&
        doom_map[gy][cur_gx] != 1) doom_py = ny;
  }

  float dx_exit = doom_px - DOOM_EXIT_X;
  float dy_exit = doom_py - DOOM_EXIT_Y;
  if (dx_exit * dx_exit + dy_exit * dy_exit < 0.36f)
  {
    doom_level_done = true;
    doom_done_ms    = millis();
    sfx_doom_win();
  }

  for (int e = 0; e < DOOM_NUM_ENEMIES; e++)
  {
    if (!doom_enemy_alive[e]) continue;
    float dx = doom_px - doom_enemy_x[e];
    float dy = doom_py - doom_enemy_y[e];
    float dist = sqrtf(dx * dx + dy * dy);
    if (dist < 0.7f) continue;
    float ndx = dx / dist * DOOM_ENEMY_SPEED;
    float ndy = dy / dist * DOOM_ENEMY_SPEED;
    float nx = doom_enemy_x[e] + ndx;
    float ny = doom_enemy_y[e] + ndy;
    int cur_gy = (int)doom_enemy_y[e];
    int gx = (int)nx;
    if (gx >= 0 && gx < DOOM_MAP_W && cur_gy >= 0 && cur_gy < DOOM_MAP_H &&
        doom_map[cur_gy][gx] == 0) doom_enemy_x[e] = nx;
    int cur_gx = (int)doom_enemy_x[e];
    int gy = (int)ny;
    if (gy >= 0 && gy < DOOM_MAP_H && cur_gx >= 0 && cur_gx < DOOM_MAP_W &&
        doom_map[gy][cur_gx] == 0) doom_enemy_y[e] = ny;
  }
}

void doom_shoot()
{
  if (current_screen != SCR_DOOM) return;
  if (doom_level_done) return;
  doom_shoot_ms = millis();
  sfx_doom_shoot();

  for (int e = 0; e < DOOM_NUM_ENEMIES; e++)
  {
    if (!doom_enemy_alive[e]) continue;
    float rel_x = doom_enemy_x[e] - doom_px;
    float rel_y = doom_enemy_y[e] - doom_py;
    float dir_x = cosf(doom_pa);
    float dir_y = sinf(doom_pa);
    float plane_x = -dir_y * tanf(DOOM_FOV / 2.0f);
    float plane_y =  dir_x * tanf(DOOM_FOV / 2.0f);
    float inv_det = 1.0f / (plane_x * dir_y - dir_x * plane_y);
    float transform_x = inv_det * (dir_y * rel_x - dir_x * rel_y);
    float transform_y = inv_det * (-plane_y * rel_x + plane_x * rel_y);
    if (transform_y < 0.3f) continue;
    float screen_x_norm = transform_x / transform_y;
    if (fabsf(screen_x_norm) > 0.15f) continue;
    bool blocked = false;
    int steps = (int)(transform_y * 4);
    for (int s = 1; s < steps; s++)
    {
      float t = (float)s / steps;
      int mx = (int)(doom_px + rel_x * t);
      int my = (int)(doom_py + rel_y * t);
      if (mx < 0 || mx >= DOOM_MAP_W || my < 0 || my >= DOOM_MAP_H) { blocked = true; break; }
      if (doom_map[my][mx] == 1) { blocked = true; break; }
    }
    if (blocked) continue;
    doom_enemy_alive[e] = false;
    sfx_doom_kill();
    break;
  }
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                          GIOCO: PAC-MAN 3D
   ==============================✌(◕‿-)✌=========================== */
#define PAC3D_FRAME_MS      60
#define PAC3D_MAP_W         16
#define PAC3D_MAP_H         16
#define PAC3D_RAY_W         2
#define PAC3D_NUM_RAYS      (OLED_WIDTH / PAC3D_RAY_W)
#define PAC3D_FOV           1.0472f
#define PAC3D_MOVE_STEP     0.08f
#define PAC3D_ROT_STEP      0.07f
#define PAC3D_MAX_DIST      10.0f
#define PAC3D_NUM_GHOSTS    4
#define PAC3D_GHOST_SPEED   0.020f
#define PAC3D_POWER_MS      8000
#define PAC3D_CATCH_DIST    0.55f
#define PAC3D_END_DELAY_MS  3000

static const uint8_t pac3d_map[PAC3D_MAP_H][PAC3D_MAP_W] = {
  {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
  {1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1},
  {1,0,1,1,1,1,0,1,1,0,1,1,1,1,0,1},
  {1,0,1,0,0,0,0,1,0,0,0,0,0,1,0,1},
  {1,0,1,0,1,1,0,1,0,1,1,1,0,1,0,1},
  {1,0,0,0,1,0,0,0,0,0,0,1,0,0,0,1},
  {1,1,1,0,1,1,1,0,1,1,0,1,1,1,1,1},
  {1,0,0,0,0,0,1,0,0,1,0,0,0,0,0,1},
  {1,0,1,1,1,0,1,1,1,1,0,1,1,1,0,1},
  {1,0,1,0,0,0,0,0,0,0,0,0,0,1,0,1},
  {1,0,1,0,1,1,1,1,1,1,1,1,0,1,0,1},
  {1,0,0,0,1,0,0,0,0,0,0,1,0,0,0,1},
  {1,1,1,0,1,1,0,1,1,0,1,1,0,1,1,1},
  {1,0,0,0,0,0,0,1,0,0,0,0,0,0,0,1},
  {1,0,1,1,1,1,1,1,0,1,1,1,1,1,0,1},
  {1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1},
};

static uint8_t pac3d_items[PAC3D_MAP_H][PAC3D_MAP_W];

static const uint16_t pac3d_ghost_bmp[16] = {
  0x3FC0, 0x7FE0, 0x7FF0, 0x739C, 0x739C, 0x7FFC, 0x7FFC, 0x7FFC,
  0x7FFC, 0x7FFC, 0x7FFC, 0x6DB4, 0x6DB4, 0x6DB4, 0x6DB4, 0x0000,
};

static float         pac3d_px = 1.5f;
static float         pac3d_py = 1.5f;
static float         pac3d_pa = 0.0f;
static uint16_t      pac3d_zbuf[PAC3D_NUM_RAYS];
static unsigned long pac3d_last_frame = 0;
static unsigned long pac3d_power_ms   = 0;
static unsigned long pac3d_end_ms     = 0;

static float pac3d_gx[PAC3D_NUM_GHOSTS] = {14.5f, 14.5f, 1.5f,  7.5f};
static float pac3d_gy[PAC3D_NUM_GHOSTS] = {1.5f,  14.5f, 14.5f, 7.5f};
static bool  pac3d_ghost_alive[PAC3D_NUM_GHOSTS] = {true, true, true, true};

static int  pac3d_score      = 0;
static int  pac3d_dots_left  = 0;
static bool pac3d_gameover   = false;
static bool pac3d_levelclear = false;

void pac3d_start()
{
  pac3d_px = 1.5f;
  pac3d_py = 1.5f;
  pac3d_pa = 0.0f;
  pac3d_score      = 0;
  pac3d_dots_left  = 0;
  pac3d_gameover   = false;
  pac3d_levelclear = false;
  pac3d_power_ms   = 0;

  for (int y = 0; y < PAC3D_MAP_H; y++)
    for (int x = 0; x < PAC3D_MAP_W; x++)
    {
      if (pac3d_map[y][x] == 0) { pac3d_items[y][x] = 1; pac3d_dots_left++; }
      else                        pac3d_items[y][x] = 0;
    }

  pac3d_items[1][1]   = 2;
  pac3d_items[1][14]  = 2;
  pac3d_items[14][1]  = 2;
  pac3d_items[14][14] = 2;

  pac3d_gx[0] = 14.5f; pac3d_gy[0] = 1.5f;
  pac3d_gx[1] = 14.5f; pac3d_gy[1] = 14.5f;
  pac3d_gx[2] = 1.5f;  pac3d_gy[2] = 14.5f;
  pac3d_gx[3] = 7.5f;  pac3d_gy[3] = 7.5f;
  for (int i = 0; i < PAC3D_NUM_GHOSTS; i++) pac3d_ghost_alive[i] = true;

  pac3d_last_frame = millis();
  current_screen   = SCR_PAC3D;
}

void pac3d_draw_sprite(float wx, float wy, const uint16_t *bmp, int bmp_w, int bmp_h)
{
  float rel_x = wx - pac3d_px;
  float rel_y = wy - pac3d_py;
  float dir_x   = cosf(pac3d_pa);
  float dir_y   = sinf(pac3d_pa);
  float plane_x = -dir_y * tanf(PAC3D_FOV / 2.0f);
  float plane_y =  dir_x * tanf(PAC3D_FOV / 2.0f);
  float inv_det = 1.0f / (plane_x * dir_y - dir_x * plane_y);
  float transform_x = inv_det * (dir_y * rel_x - dir_x * rel_y);
  float transform_y = inv_det * (-plane_y * rel_x + plane_x * rel_y);
  if (transform_y <= 0.3f) return;
  int sprite_screen_x = (int)((OLED_WIDTH / 2) * (1 + transform_x / transform_y));
  int sprite_h = abs((int)(OLED_HEIGHT / transform_y));
  int sprite_w = sprite_h;
  if (sprite_h < 2) return;
  int draw_start_y = -sprite_h / 2 + OLED_HEIGHT / 2;
  int draw_end_y   =  sprite_h / 2 + OLED_HEIGHT / 2;
  if (draw_start_y < 0) draw_start_y = 0;
  if (draw_end_y > OLED_HEIGHT) draw_end_y = OLED_HEIGHT;
  int draw_start_x = -sprite_w / 2 + sprite_screen_x;
  int draw_end_x   =  sprite_w / 2 + sprite_screen_x;
  if (draw_start_x < 0) draw_start_x = 0;
  if (draw_end_x > OLED_WIDTH) draw_end_x = OLED_WIDTH;

  for (int stripe = draw_start_x; stripe < draw_end_x; stripe++)
  {
    int ray_idx = stripe / PAC3D_RAY_W;
    if (ray_idx < 0 || ray_idx >= PAC3D_NUM_RAYS) continue;
    if (pac3d_zbuf[ray_idx] > 0 && transform_y > (pac3d_zbuf[ray_idx] / 64.0f)) continue;
    int tex_x = (int)(256 * (stripe - (-sprite_w / 2 + sprite_screen_x))
                      * bmp_w / sprite_w) / 256;
    if (tex_x < 0 || tex_x >= bmp_w) continue;
    for (int y = draw_start_y; y < draw_end_y; y++)
    {
      int d = y * 256 - OLED_HEIGHT * 128 + sprite_h * 128;
      int tex_y = ((d * bmp_h) / sprite_h) / 256;
      if (tex_y < 0 || tex_y >= bmp_h) continue;
      if (bmp[tex_y] & (1 << (bmp_w - 1 - tex_x)))
        display.drawPixel(stripe, y, SSD1306_WHITE);
    }
  }
}

void pac3d_draw_floor_dot(float wx, float wy, bool is_power)
{
  float rel_x = wx - pac3d_px;
  float rel_y = wy - pac3d_py;
  float dir_x   = cosf(pac3d_pa);
  float dir_y   = sinf(pac3d_pa);
  float plane_x = -dir_y * tanf(PAC3D_FOV / 2.0f);
  float plane_y =  dir_x * tanf(PAC3D_FOV / 2.0f);
  float inv_det = 1.0f / (plane_x * dir_y - dir_x * plane_y);
  float transform_x = inv_det * (dir_y * rel_x - dir_x * rel_y);
  float transform_y = inv_det * (-plane_y * rel_x + plane_x * rel_y);
  if (transform_y <= 0.4f || transform_y > PAC3D_MAX_DIST) return;
  int sx = (int)((OLED_WIDTH / 2) * (1 + transform_x / transform_y));
  if (sx < 0 || sx >= OLED_WIDTH) return;
  int ray_idx = sx / PAC3D_RAY_W;
  if (ray_idx >= 0 && ray_idx < PAC3D_NUM_RAYS &&
      pac3d_zbuf[ray_idx] > 0 && transform_y > (pac3d_zbuf[ray_idx] / 64.0f)) return;
  int sy = OLED_HEIGHT / 2 + (int)(OLED_HEIGHT / (2.0f * transform_y));
  if (sy < OLED_HEIGHT / 2 || sy >= OLED_HEIGHT) return;
  int size = is_power ? 3 : 2;
  for (int dy = 0; dy < size; dy++)
    for (int dx = 0; dx < size; dx++)
    {
      int px = sx + dx - size / 2;
      int py = sy + dy - size / 2;
      if (px >= 0 && px < OLED_WIDTH && py >= 0 && py < OLED_HEIGHT)
        display.drawPixel(px, py, SSD1306_WHITE);
    }
}

void pac3d_draw()
{
  display.clearDisplay();
  float dir_x   = cosf(pac3d_pa);
  float dir_y   = sinf(pac3d_pa);
  float plane_x = -dir_y * tanf(PAC3D_FOV / 2.0f);
  float plane_y =  dir_x * tanf(PAC3D_FOV / 2.0f);

  for (int i = 0; i < PAC3D_NUM_RAYS; i++)
  {
    float cam_x = 2.0f * i / (float)PAC3D_NUM_RAYS - 1.0f;
    float ray_dir_x = dir_x + plane_x * cam_x;
    float ray_dir_y = dir_y + plane_y * cam_x;
    int map_x = (int)pac3d_px;
    int map_y = (int)pac3d_py;
    float delta_x = (ray_dir_x == 0) ? 1e30f : fabsf(1.0f / ray_dir_x);
    float delta_y = (ray_dir_y == 0) ? 1e30f : fabsf(1.0f / ray_dir_y);
    int   step_x, step_y;
    float side_dist_x, side_dist_y;
    if (ray_dir_x < 0) { step_x = -1; side_dist_x = (pac3d_px - map_x) * delta_x; }
    else               { step_x =  1; side_dist_x = (map_x + 1.0f - pac3d_px) * delta_x; }
    if (ray_dir_y < 0) { step_y = -1; side_dist_y = (pac3d_py - map_y) * delta_y; }
    else               { step_y =  1; side_dist_y = (map_y + 1.0f - pac3d_py) * delta_y; }

    bool hit = false;
    int  side = 0;
    int  guard = 0;
    while (!hit && guard++ < 64)
    {
      if (side_dist_x < side_dist_y) { side_dist_x += delta_x; map_x += step_x; side = 0; }
      else                            { side_dist_y += delta_y; map_y += step_y; side = 1; }
      if (map_x < 0 || map_x >= PAC3D_MAP_W || map_y < 0 || map_y >= PAC3D_MAP_H) break;
      if (pac3d_map[map_y][map_x] == 1) hit = true;
    }

    float perp_dist;
    if (side == 0) perp_dist = side_dist_x - delta_x;
    else           perp_dist = side_dist_y - delta_y;
    if (perp_dist < 0.15f) perp_dist = 0.15f;
    uint16_t zdepth = (uint16_t)(perp_dist * 64.0f);
    if (zdepth > 65000) zdepth = 65000;
    pac3d_zbuf[i] = zdepth;
    if (perp_dist > PAC3D_MAX_DIST) continue;
    int col_h = (int)(OLED_HEIGHT / perp_dist);
    if (col_h > OLED_HEIGHT) col_h = OLED_HEIGHT;
    if (col_h < 1) col_h = 1;
    int y0 = (OLED_HEIGHT - col_h) / 2;
    int px = i * PAC3D_RAY_W;
    display.drawFastVLine(px, y0, col_h, SSD1306_WHITE);
    if (PAC3D_RAY_W > 1) display.drawFastVLine(px + 1, y0, col_h, SSD1306_WHITE);
  }

  for (int y = 0; y < PAC3D_MAP_H; y++)
    for (int x = 0; x < PAC3D_MAP_W; x++)
    {
      if (pac3d_items[y][x] == 0) continue;
      pac3d_draw_floor_dot(x + 0.5f, y + 0.5f, pac3d_items[y][x] == 2);
    }

  for (int g = 0; g < PAC3D_NUM_GHOSTS; g++)
  {
    if (!pac3d_ghost_alive[g]) continue;
    pac3d_draw_sprite(pac3d_gx[g], pac3d_gy[g], pac3d_ghost_bmp, 16, 16);
  }

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.print(pac3d_score);

  if (pac3d_power_ms > 0)
  {
    display.setCursor(OLED_WIDTH - 36, 0);
    display.print("POWER");
  }

  if (pac3d_gameover || pac3d_levelclear)
  {
    display.fillRect(0, 11, OLED_WIDTH, 11, SSD1306_BLACK);
    display.drawRect(0, 11, OLED_WIDTH, 11, SSD1306_WHITE);
    display.setCursor(2, 13);
    display.print(pac3d_levelclear ? "LIVELLO COMPLETATO" : "GAME OVER");
  }
  display.display();
}

void pac3d_ghost_move(int i)
{
  float dx = pac3d_px - pac3d_gx[i];
  float dy = pac3d_py - pac3d_gy[i];
  float dist = sqrtf(dx * dx + dy * dy);
  if (dist < 0.01f) return;
  float speed = PAC3D_GHOST_SPEED;
  if (pac3d_power_ms > 0) speed = -speed;
  float nx = pac3d_gx[i] + (dx / dist) * speed;
  float ny = pac3d_gy[i] + (dy / dist) * speed;
  int gx = (int)nx;
  int gy = (int)pac3d_gy[i];
  if (gx >= 0 && gx < PAC3D_MAP_W && gy >= 0 && gy < PAC3D_MAP_H &&
      pac3d_map[gy][gx] != 1) pac3d_gx[i] = nx;
  gx = (int)pac3d_gx[i];
  gy = (int)ny;
  if (gx >= 0 && gx < PAC3D_MAP_W && gy >= 0 && gy < PAC3D_MAP_H &&
      pac3d_map[gy][gx] != 1) pac3d_gy[i] = ny;
}

void pac3d_update(int8_t joy_x, int8_t joy_y)
{
  if (pac3d_gameover || pac3d_levelclear)
  {
    if (millis() - pac3d_end_ms > PAC3D_END_DELAY_MS)
    {
      current_screen   = SCR_MENU;
      menu_cursor      = 9;
      menu_activity_ms = millis();
      display_show_menu();
    }
    return;
  }

  if (pac3d_power_ms > 0 && (millis() - pac3d_power_ms) > PAC3D_POWER_MS)
    pac3d_power_ms = 0;

  if (joy_x < -20) pac3d_pa -= PAC3D_ROT_STEP;
  if (joy_x >  20) pac3d_pa += PAC3D_ROT_STEP;

  float move = 0.0f;
  if (joy_y < -20) move =  PAC3D_MOVE_STEP;
  if (joy_y >  20) move = -PAC3D_MOVE_STEP;

  if (move != 0.0f)
  {
    float nx = pac3d_px + cosf(pac3d_pa) * move;
    float ny = pac3d_py + sinf(pac3d_pa) * move;
    int cur_gy = (int)pac3d_py;
    int gx = (int)nx;
    if (gx >= 0 && gx < PAC3D_MAP_W && cur_gy >= 0 && cur_gy < PAC3D_MAP_H &&
        pac3d_map[cur_gy][gx] != 1) pac3d_px = nx;
    int cur_gx = (int)pac3d_px;
    int gy = (int)ny;
    if (gy >= 0 && gy < PAC3D_MAP_H && cur_gx >= 0 && cur_gx < PAC3D_MAP_W &&
        pac3d_map[gy][cur_gx] != 1) pac3d_py = ny;
  }

  int cx = (int)pac3d_px;
  int cy = (int)pac3d_py;
  if (cx >= 0 && cx < PAC3D_MAP_W && cy >= 0 && cy < PAC3D_MAP_H &&
      pac3d_items[cy][cx] != 0)
  {
    if (pac3d_items[cy][cx] == 2) { pac3d_power_ms = millis(); sfx_pac_power(); }
    else                            { sfx_pac_eat(); }
    pac3d_score++;
    pac3d_dots_left--;
    pac3d_items[cy][cx] = 0;
    if (pac3d_dots_left <= 0) { pac3d_levelclear = true; pac3d_end_ms = millis(); sfx_pac_win(); }
  }

  for (int g = 0; g < PAC3D_NUM_GHOSTS; g++)
  {
    if (!pac3d_ghost_alive[g]) continue;
    pac3d_ghost_move(g);
    float dx = pac3d_px - pac3d_gx[g];
    float dy = pac3d_py - pac3d_gy[g];
    if ((dx * dx + dy * dy) < PAC3D_CATCH_DIST * PAC3D_CATCH_DIST)
    {
      if (pac3d_power_ms > 0) { pac3d_ghost_alive[g] = false; pac3d_score += 10; sfx_pac_ghost(); }
      else                    { pac3d_gameover = true; pac3d_end_ms = millis(); sfx_pac_die(); }
    }
  }
}

/* ============================┌∩┐(◣_◢)┌∩┐=========================
                          BUZZER / MUSICHE
   ==============================✌(◕‿-)✌=========================== */

// Frequenze note (Hz)
#define NOTE_C5   523
#define NOTE_D5   587
#define NOTE_E5   659
#define NOTE_F5   698
#define NOTE_G5   784
#define NOTE_A5   880
#define NOTE_B5   988
#define NOTE_C6  1047
#define NOTE_REST   0

struct Note {
  uint16_t freq;
  uint16_t dur;
};


/* Prima */
/*
// Melodia di boot: do-mi-sol-do (fanfara)
static const Note BOOT_MELODY[] = {
  { NOTE_C5, 120 },
  { NOTE_E5, 120 },
  { NOTE_G5, 120 },
  { NOTE_C6, 350 },
  { NOTE_REST, 80 },
};
*/


/* Dopo */
/*
// Frequenze aggiuntive per il boot in stile GameCube
#define NOTE_FS5   740    // Fa#5
#define NOTE_A5    880    // La5
#define NOTE_D6   1175    // Re6
#define NOTE_FS6  1480    // Fa#6

// Melodia di boot in stile GameCube:
// Fa#5 - La5 - Re6 - Fa#6 (tenuto) - Re6 - La5 (risoluzione finale)
static const Note BOOT_MELODY[] = {
  { NOTE_FS5,  100 },   // arpeggio ascendente
  { NOTE_A5,   100 },
  { NOTE_D6,   100 },
  { NOTE_FS6,  500 },   // il "ding" tenuto in alto
  { NOTE_D6,   150 },   // discesa
  { NOTE_A5,   500 },   // risoluzione finale
  { NOTE_REST, 100 },
}; */

/* in uso boot melody */

// Frequenze per il boot in stile Windows 95
#define NOTE_G4    392    // Sol4 (nota grave di apertura)
#define NOTE_A4    440    // La4
#define NOTE_C5b   523    // Do5
#define NOTE_E5b   659    // Mi5
#define NOTE_G5b   784    // Sol5
#define NOTE_C6b  1047    // Do6
#define NOTE_E6b  1319    // Mi6

// Melodia di boot stile Windows 95:
// apertura grave sostenuta, arpeggio ascendente, "ta-daaa" finale
static const Note BOOT_MELODY[] = {
  { NOTE_G4,   400 },   // nota grave di apertura (atmosfera)
  { NOTE_C5b,  100 },   // arpeggio ascendente
  { NOTE_E5b,  100 },
  { NOTE_G5b,  100 },
  { NOTE_C6b,  100 },
  { NOTE_E6b,  100 },
  { NOTE_G5b,  200 },   // breve ricaduta
  { NOTE_C6b,  700 },   // "ta-daaa" - sustain finale
  { NOTE_REST, 150 },
};

/* END: boot melody */

static const uint8_t BOOT_MELODY_LEN = sizeof(BOOT_MELODY) / sizeof(Note);

static uint8_t       boot_note_idx = 0;
static unsigned long boot_note_ms  = 0;
static bool          boot_playing  = false;

void buzzer_boot_start()
{
  boot_note_idx = 0;
  boot_note_ms  = millis();
  boot_playing  = true;

  if (BOOT_MELODY[0].freq > 0)
    tone(PIN_BUZZER, BOOT_MELODY[0].freq, BOOT_MELODY[0].dur);
  else
    noTone(PIN_BUZZER);
}

void buzzer_boot_update()
{
  if (!boot_playing) return;
  if (millis() - boot_note_ms < BOOT_MELODY[boot_note_idx].dur) return;

  boot_note_idx++;
  boot_note_ms = millis();

  if (boot_note_idx >= BOOT_MELODY_LEN)
  {
    noTone(PIN_BUZZER);
    boot_playing = false;
    return;
  }

  if (BOOT_MELODY[boot_note_idx].freq > 0)
    tone(PIN_BUZZER, BOOT_MELODY[boot_note_idx].freq,
         BOOT_MELODY[boot_note_idx].dur);
  else
    noTone(PIN_BUZZER);
}

// Bip semplice (utile per effetti futuri nei giochi)
void buzzer_beep(uint16_t freq, uint16_t dur_ms)
{
  if (freq == 0) { noTone(PIN_BUZZER); return; }
  tone(PIN_BUZZER, freq, dur_ms);
}

/* ============================┌∩┐(◣_◢)┌∩┐=========================
                        EFFETTI SONORI (SFX)
   ==============================✌(◕‿-)✌=========================== */

// --- Menu ---
static inline void sfx_menu_scroll() { buzzer_beep(1400,  20); }
static inline void sfx_menu_change() { buzzer_beep(1800,  30); }
static inline void sfx_menu_enter()  { buzzer_beep(1000,  60); }
static inline void sfx_menu_exit()   { buzzer_beep( 700,  60); }

// --- Pong ---
static inline void sfx_pong_paddle() { buzzer_beep( 900,  25); }
static inline void sfx_pong_wall()   { buzzer_beep( 700,  20); }
static inline void sfx_pong_score()  { buzzer_beep(1500,  80); }

// --- Racer ---
static inline void sfx_racer_point() { buzzer_beep(1200,  25); }
static inline void sfx_racer_crash() { buzzer_beep( 200, 400); }

// --- Doom ---
static inline void sfx_doom_shoot()  { buzzer_beep( 180,  60); }
static inline void sfx_doom_kill()   { buzzer_beep( 350, 120); }
static inline void sfx_doom_win()    { buzzer_beep(1200, 200); }

// --- Pac3D ---
static inline void sfx_pac_eat()     { buzzer_beep(1000,  20); }
static inline void sfx_pac_power()   { buzzer_beep(1400, 120); }
static inline void sfx_pac_ghost()   { buzzer_beep(2000, 120); }
static inline void sfx_pac_die()     { buzzer_beep( 300, 500); }
static inline void sfx_pac_win()     { buzzer_beep(1600, 250); }


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                    BLUETOOTH + USB HID
   ==============================✌(◕‿-)✌=========================== */
BLEDis               bledis;
BLEHidGamepad        blegamepad;
hid_gamepad_report_t gp_report;

uint8_t const desc_hid_report[] = {
  TUD_HID_REPORT_DESC_GAMEPAD()
};

Adafruit_USBD_HID usb_hid(desc_hid_report, sizeof(desc_hid_report),
                          HID_ITF_PROTOCOL_NONE, 2, false);


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                        CONVERSIONE ADC -> ASSE HID
   ==============================✌(◕‿-)✌=========================== */
/* OLD
int8_t adc_to_axis(int raw, bool invert)
{
  long value = map(raw, 0, 1023, -127, 127);
  if (invert) value = -value;
  if (value > -ADC_DEADZONE && value < ADC_DEADZONE) value = 0;
  if (value < -127) value = -127;
  if (value >  127) value =  127;
  return (int8_t)value;
}
*/
/* PER AUTO CALIBRAZIONE*/
int8_t adc_to_axis(int raw, int center, bool invert)
{
  long value;
  if (raw >= center)
    value = map(raw, center, 1023, 0, 127);
  else
    value = map(raw, 0, center, -127, 0);

  if (invert) value = -value;
  if (value > -ADC_DEADZONE && value < ADC_DEADZONE) value = 0;
  if (value < -127) value = -127;
  if (value >  127) value =  127;
  return (int8_t)value;
}

/* END: AUTO CALIBRAZIONE*/

/* ============================┌∩┐(◣_◢)┌∩┐=========================
                   GPIO DIRETTO PULSANTE JOYSTICK (P1.00)
   ==============================✌(◕‿-)✌=========================== */
// Accesso diretto al GPIO per il pulsante joystick (P1.00)
static inline NRF_GPIO_Type* joy_sw_port() { return JOY_SW_PORT ? NRF_P1 : NRF_P0; }

void joy_sw_init(bool pullup)
{
  joy_sw_port()->PIN_CNF[JOY_SW_PIN] =
      (GPIO_PIN_CNF_DIR_Input      << GPIO_PIN_CNF_DIR_Pos)   |
      (GPIO_PIN_CNF_INPUT_Connect  << GPIO_PIN_CNF_INPUT_Pos) |
      ((pullup ? GPIO_PIN_CNF_PULL_Pullup : GPIO_PIN_CNF_PULL_Disabled) << GPIO_PIN_CNF_PULL_Pos) |
      (GPIO_PIN_CNF_DRIVE_S0S1     << GPIO_PIN_CNF_DRIVE_Pos) |
      (GPIO_PIN_CNF_SENSE_Disabled << GPIO_PIN_CNF_SENSE_Pos);
}

int joy_sw_read()
{
  return ((joy_sw_port()->IN >> JOY_SW_PIN) & 1UL) ? HIGH : LOW;
}

// Inizializza / legge un pulsante qualsiasi (normale o via registro)
void btn_init(int i)
{
  if (btn_pins[i] == PIN_JOY_SW) joy_sw_init(btn_pullup[i]);
  else pinMode(btn_pins[i], btn_pullup[i] ? INPUT_PULLUP : INPUT);
}

int btn_read(int i)
{
  if (btn_pins[i] == PIN_JOY_SW) return joy_sw_read();
  return digitalRead(btn_pins[i]);
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                        LETTURA PULSANTI CON DEBOUNCE
   ==============================✌(◕‿-)✌=========================== */
void update_buttons()
{
  for (int i = 0; i < NUM_BUTTONS; i++)
  {
    int reading = btn_read(i);
    if (reading == btn_state[i]) { btn_count[i] = 0; }
    else
    {
      btn_count[i]++;
      if (btn_count[i] >= DEBOUNCE_N)
      {
        if (reading == btn_active_lvl[i] && btn_state[i] != btn_active_lvl[i])
        {
          mark_activity();
          if (current_screen != SCR_MENU) trigger_explosion(i);
        }
        btn_state[i] = reading;
        btn_count[i] = 0;
      }
    }
  }
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                    LETTURA PULSANTI MENU (con SHORT/LONG)
   ==============================✌(◕‿-)✌=========================== */
MenuEvent read_menu_button(uint8_t i)
{
  int reading = digitalRead(menu_pins[i]);
  MenuEvent ev = MENU_NONE;

  if (reading != menu_state[i])
  {
    menu_count[i]++;
    if (menu_count[i] >= MENU_DEBOUNCE_N)
    {
      menu_state[i] = reading;
      menu_count[i] = 0;
      if (reading == LOW)
      {
        menu_press_ms[i]   = millis();
        menu_long_fired[i] = false;
      }
      else
      {
        unsigned long held = millis() - menu_press_ms[i];
        if (!menu_long_fired[i] && held < MENU_LONGPRESS_MS) ev = MENU_SHORT;
      }
    }
  }
  else menu_count[i] = 0;

  if (menu_state[i] == LOW && !menu_long_fired[i] &&
      (millis() - menu_press_ms[i] >= MENU_LONGPRESS_MS))
  {
    menu_long_fired[i] = true;
    ev = MENU_LONG;
  }

  return ev;
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                       AZIONI DEL MENU
   ==============================✌(◕‿-)✌=========================== */
void change_menu_value(int idx)
{
  switch (idx)
  {
    case 0:
      cfg_ble_on = !cfg_ble_on;
      if (cfg_ble_on)
      {
        Bluefruit.Advertising.start(0);
      }
      else
      {
        // Forza la disconnessione e ferma l'advertising
        Bluefruit.Advertising.stop();
        if (Bluefruit.connected())
        {
          // Disconnette tutti i centrali collegati
          Bluefruit.disconnect(Bluefruit.connHandle());
        }
      }
      break;

    case 1:
      cfg_ring_on = !cfg_ring_on;
      ring_is_cleared = false;
      break;

    case 2:
      if      (cfg_rf_power == 0) cfg_rf_power = 4;
      else if (cfg_rf_power == 4) cfg_rf_power = 8;
      else                        cfg_rf_power = 0;
      Bluefruit.setTxPower(cfg_rf_power);
      break;

    case 3:
      if (cfg_brightness <= 224) cfg_brightness += 32;
      else                       cfg_brightness = 0;
      ring.setBrightness(cfg_brightness);
      break;

    case 4: cfg_invert_x = !cfg_invert_x; break;
    case 5: cfg_invert_y = !cfg_invert_y; break;
    case 6: pong_start();  break;
    case 7: racer_start(); break;
    case 8: doom_start();  break;
    case 9: pac3d_start(); break;

    case 10:  // Reset
      display.clearDisplay();
      display.setTextColor(SSD1306_WHITE);
      display.setTextSize(2);
      display.setCursor(4, 4);
      display.println("Reboot...");
      display.display();
      for (int i = 0; i < LED_COUNT; i++) ring.setPixelColor(i, 0);
      ring.show();
      delay(600);
      NVIC_SystemReset();
      break;
  }
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                       IDLE / SCREENSAVER: MARK ACTIVITY
   ==============================✌(◕‿-)✌=========================== */
void mark_activity()
{
  last_activity_ms = millis();
  if (current_screen == SCR_SCREENSAVER)
  {
    saver_sfx_reset();   // ferma la sirena/waka all'uscita
    current_screen  = SCR_BLE_NAME;
    screen_start_ms = millis();
    display_show_ble_name();
  }
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                             AVVIO BLUETOOTH
   ==============================✌(◕‿-)✌=========================== */
void setup_ble()
{
  Bluefruit.begin();
  Bluefruit.setTxPower(cfg_rf_power);
  Bluefruit.setName(BLE_NAME);
  bledis.setManufacturer("MatixVision");
  bledis.setModel("VectrexPad nRF52840");
  bledis.begin();
  blegamepad.begin();
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addTxPower();
  Bluefruit.Advertising.addAppearance(BLE_APPEARANCE_HID_GAMEPAD);
  Bluefruit.Advertising.addService(blegamepad);
  Bluefruit.ScanResponse.addName();
  //Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.restartOnDisconnect(false);
  Bluefruit.Advertising.setInterval(32, 244);
  Bluefruit.Advertising.setFastTimeout(30);
  Bluefruit.Advertising.start(0);
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                             AVVIO DISPLAY
   ==============================✌(◕‿-)✌=========================== */
void setup_display()
{
  Wire.setPins(OLED_SDA, OLED_SCL);
  Wire.begin();
  Wire.setClock(100000);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR))
  {
    Serial.println("!! SSD1306 non trovato");
    return;
  }
  display.clearDisplay();
  display.display();
  splash_x         = OLED_WIDTH;
  splash_last_step = millis();
  last_activity_ms = millis();
  current_screen   = SCR_SPLASH;
  display_draw_splash_step();
  Serial.println("Display SSD1306 OK");
}

/* ============================┌∩┐(◣_◢)┌∩┐=========================
                       CALIBRAZIONE JOYSTICK
   ==============================✌(◕‿-)✌=========================== */
void joystick_calibrate()
{
  long sum_x = 0;
  long sum_y = 0;
  for (int i = 0; i < JOY_CALIB_SAMPLES; i++)
  {
    sum_x += analogRead(PIN_JOY_X);
    sum_y += analogRead(PIN_JOY_Y);
    delay(5);
  }
  joy_x_center = (int)(sum_x / JOY_CALIB_SAMPLES);
  joy_y_center = (int)(sum_y / JOY_CALIB_SAMPLES);
  Serial.print("Joystick calibrato: X_center=");
  Serial.print(joy_x_center);
  Serial.print("  Y_center=");
  Serial.println(joy_y_center);
}

/* ============================┌∩┐(◣_◢)┌∩┐=========================
                                  SETUP
   ==============================✌(◕‿-)✌=========================== */
void setup()
{
  Serial.begin(115200);

  // USB HID il prima possibile, subito dopo Serial
  usb_hid.setPollInterval(2);
  usb_hid.begin();

  // Nome dispositivo USB visibile al PC
  TinyUSBDevice.setManufacturerDescriptor("MatixVision");
  TinyUSBDevice.setProductDescriptor("Vectrex-X32 BLE/USB PAD Vision"); // massimo 32 caratteri: Vectrex BLE/USB Joypad MatixVisi


  {
    unsigned long t0 = millis();
    while (!Serial && (millis() - t0) < 3000) delay(10);
  }
  randomSeed(micros() ^ (uint32_t)analogRead(PIN_JOY_X));
  for (int i = 0; i < NUM_BUTTONS; i++)
    btn_init(i);
  
  // Pulsanti menu (pull-up interno)
  for (int i = 0; i < NUM_MENU_BTNS; i++)
    pinMode(menu_pins[i], INPUT_PULLUP);

  // Buzzer
  pinMode(PIN_BUZZER, OUTPUT);
  noTone(PIN_BUZZER);
  buzzer_boot_start();

  analogReadResolution(10);
  joystick_calibrate();
  memset(&gp_report, 0, sizeof(gp_report));

  setup_display();

  ring.begin();
  ring.setBrightness(cfg_brightness);
  ring.show();

  setup_ble();

  Serial.println();
  Serial.println("==============================");
  Serial.println(" Vectrex BLE/USB Joypad + Games");
  Serial.println(" Menu: long-press MENU");
  Serial.println("==============================");
}


/* ============================┌∩┐(◣_◢)┌∩┐=========================
                             LOOP PRINCIPALE
   ==============================✌(◕‿-)✌=========================== */
void loop()
{
  unsigned long now = millis();

  // Aggiorna la melodia di boot (non bloccante)
  buzzer_boot_update();

  /* ---------- Idle -> Screensaver ---------- */
  if (current_screen == SCR_BLE_NAME && (now - last_activity_ms > IDLE_TIMEOUT_MS))
  {
    current_screen   = SCR_SCREENSAVER;
    saver_frame      = 0;
    saver_last_frame = now;
    saver_sfx_reset();   // reset suoni all'ingresso
    display.clearDisplay();
    display.display();
  }

  /* ---------- Rendering screensaver ---------- */
  if (current_screen == SCR_SCREENSAVER)
  {
    if (now - saver_last_frame >= SAVER_FRAME_MS)
    {
      saver_last_frame = now;
      saver_frame++;
      display_draw_screensaver();
    }
  }

  /* ---------- Splash scorrevole ---------- */
  if (current_screen == SCR_SPLASH)
  {
    if (now - splash_last_step >= SPLASH_STEP_MS)
    {
      splash_last_step = now;
      splash_x -= SPLASH_PIXELS_STEP;
      int text_w = (int)strlen(SPLASH_TEXT) * SPLASH_CHAR_W;
      if (splash_x < -text_w)
      {
        current_screen  = SCR_BLE_NAME;
        screen_start_ms = now;
        display_show_ble_name();
      }
      else display_draw_splash_step();
    }
  }

  /* ---------- Game loop (Pong) ---------- */
  if (current_screen == SCR_PONG)
  {
    MenuEvent evMenuP = read_menu_button(IDX_MENU_BTN);
    if (evMenuP == MENU_LONG)
    {
      current_screen   = SCR_MENU;
      menu_cursor      = 6;
      menu_activity_ms = now;
      display_show_menu();
      return;
    }
    read_menu_button(IDX_SELECT_BTN);

    if (now - pong_last_frame >= PONG_FRAME_MS)
    {
      pong_last_frame = now;
      int raw_jy = analogRead(PIN_JOY_Y);
      //int8_t jy  = adc_to_axis(raw_jy, cfg_invert_y);
      int8_t jy  = adc_to_axis(raw_jy, joy_y_center, cfg_invert_y);
      pong_update(jy);
      pong_draw();
    }

    bool any_conn = (cfg_ble_on && Bluefruit.connected())
                 || (TinyUSBDevice.mounted() && usb_hid.ready());
    update_led_ring(any_conn);
    gp_report.x = 0; gp_report.y = 0; gp_report.buttons = 0;
    if (cfg_ble_on && Bluefruit.connected()) blegamepad.report(&gp_report);
    if (TinyUSBDevice.mounted() && usb_hid.ready())
      usb_hid.sendReport(0, &gp_report, sizeof(gp_report));
    delay(5);
    return;
  }

  /* ---------- Game loop (Racer) ---------- */
  if (current_screen == SCR_RACER)
  {
    MenuEvent evMenuR = read_menu_button(IDX_MENU_BTN);
    if (evMenuR == MENU_LONG)
    {
      current_screen   = SCR_MENU;
      menu_cursor      = 7;
      menu_activity_ms = now;
      display_show_menu();
      return;
    }
    read_menu_button(IDX_SELECT_BTN);

    if (now - racer_last_frame >= RACER_FRAME_MS)
    {
      racer_last_frame = now;
      int raw_jx = analogRead(PIN_JOY_X);
      //int8_t jx  = adc_to_axis(raw_jx, cfg_invert_x);
      int8_t jx  = adc_to_axis(raw_jx, joy_x_center, cfg_invert_x);
      racer_update(jx);
      racer_draw();
    }

    bool any_conn = (cfg_ble_on && Bluefruit.connected())
                 || (TinyUSBDevice.mounted() && usb_hid.ready());
    update_led_ring(any_conn);
    gp_report.x = 0; gp_report.y = 0; gp_report.buttons = 0;
    if (cfg_ble_on && Bluefruit.connected()) blegamepad.report(&gp_report);
    if (TinyUSBDevice.mounted() && usb_hid.ready())
      usb_hid.sendReport(0, &gp_report, sizeof(gp_report));
    delay(5);
    return;
  }

  /* ---------- Game loop (Doom) ---------- */
  if (current_screen == SCR_DOOM)
  {
    MenuEvent evMenuD = read_menu_button(IDX_MENU_BTN);
    if (evMenuD == MENU_LONG)
    {
      current_screen   = SCR_MENU;
      menu_cursor      = 8;
      menu_activity_ms = now;
      display_show_menu();
      return;
    }
    read_menu_button(IDX_SELECT_BTN);

    static int doom_prev_btn1 = -1;
    if (doom_prev_btn1 < 0) doom_prev_btn1 = digitalRead(PIN_BTN_1);
    int b1 = digitalRead(PIN_BTN_1);
    if (b1 == BTN_ACTIVE && doom_prev_btn1 == BTN_IDLE) doom_shoot();
    doom_prev_btn1 = b1;

    if (now - doom_last_frame >= DOOM_FRAME_MS)
    {
      doom_last_frame = now;
      int raw_jx = analogRead(PIN_JOY_X);
      int raw_jy = analogRead(PIN_JOY_Y);
      //int8_t jx  = adc_to_axis(raw_jx, cfg_invert_x);
      int8_t jx  = adc_to_axis(raw_jx, joy_x_center, cfg_invert_x);
      //int8_t jy  = adc_to_axis(raw_jy, cfg_invert_y);
      int8_t jy  = adc_to_axis(raw_jy, joy_y_center, cfg_invert_y);
      doom_update(jx, jy);
      doom_draw();
    }

    bool any_conn = (cfg_ble_on && Bluefruit.connected())
                 || (TinyUSBDevice.mounted() && usb_hid.ready());
    update_led_ring(any_conn);
    gp_report.x = 0; gp_report.y = 0; gp_report.buttons = 0;
    if (cfg_ble_on && Bluefruit.connected()) blegamepad.report(&gp_report);
    if (TinyUSBDevice.mounted() && usb_hid.ready())
      usb_hid.sendReport(0, &gp_report, sizeof(gp_report));
    delay(5);
    return;
  }

  /* ---------- Game loop (Pac3D) ---------- */
  if (current_screen == SCR_PAC3D)
  {
    MenuEvent evMenuPc = read_menu_button(IDX_MENU_BTN);
    if (evMenuPc == MENU_LONG)
    {
      current_screen   = SCR_MENU;
      menu_cursor      = 9;
      menu_activity_ms = now;
      display_show_menu();
      return;
    }
    read_menu_button(IDX_SELECT_BTN);

    if (now - pac3d_last_frame >= PAC3D_FRAME_MS)
    {
      pac3d_last_frame = now;
      int raw_jx = analogRead(PIN_JOY_X);
      int raw_jy = analogRead(PIN_JOY_Y);
      //int8_t jx  = adc_to_axis(raw_jx, cfg_invert_x);
      int8_t jx  = adc_to_axis(raw_jx, joy_x_center, cfg_invert_x);
      //int8_t jy  = adc_to_axis(raw_jy, cfg_invert_y);
      int8_t jy  = adc_to_axis(raw_jy, joy_y_center, cfg_invert_y);
      pac3d_update(jx, jy);
      pac3d_draw();
    }

    bool any_conn = (cfg_ble_on && Bluefruit.connected())
                 || (TinyUSBDevice.mounted() && usb_hid.ready());
    update_led_ring(any_conn);
    gp_report.x = 0; gp_report.y = 0; gp_report.buttons = 0;
    if (cfg_ble_on && Bluefruit.connected()) blegamepad.report(&gp_report);
    if (TinyUSBDevice.mounted() && usb_hid.ready())
      usb_hid.sendReport(0, &gp_report, sizeof(gp_report));
    delay(5);
    return;
  }

  /* ---------- Pulsanti MENU / SELECT ---------- */
  MenuEvent evMenu   = read_menu_button(IDX_MENU_BTN);
  MenuEvent evSelect = read_menu_button(IDX_SELECT_BTN);

  if (evMenu   != MENU_NONE) mark_activity();
  if (evSelect != MENU_NONE) mark_activity();

  if (evMenu == MENU_LONG)
  {
    if (current_screen == SCR_MENU)
    {
      current_screen  = SCR_BLE_NAME;
      screen_start_ms = now;
      display_show_ble_name();
    }
    else
    {
      current_screen   = SCR_MENU;
      menu_cursor      = 0;
      menu_activity_ms = now;
      display_show_menu();
      sfx_menu_enter();
    }
  }
  else if (evMenu == MENU_SHORT && current_screen == SCR_MENU)
  {
    menu_cursor = (menu_cursor + 1) % MENU_ITEMS;
    menu_activity_ms = now;
    display_show_menu();
    sfx_menu_scroll();
  }

  if (evSelect == MENU_SHORT && current_screen == SCR_MENU)
  {
    change_menu_value(menu_cursor);
    menu_activity_ms = now;
    display_show_menu();
    sfx_menu_change();
  }

  if (current_screen == SCR_MENU && (now - menu_activity_ms > MENU_TIMEOUT_MS))
  {
    current_screen  = SCR_BLE_NAME;
    screen_start_ms = now;
    display_show_ble_name();
  }

  update_buttons();

  bool ble_connected = cfg_ble_on && Bluefruit.connected();
  bool usb_ready     = TinyUSBDevice.mounted() && usb_hid.ready();

  //update_led_ring(ble_connected || usb_ready);
  update_led_ring(ble_connected);

  if (!ble_connected && !usb_ready)
  {
    delay(10);
    return;
  }

  int raw_x = analogRead(PIN_JOY_X);
  int raw_y = analogRead(PIN_JOY_Y);
  //gp_report.x = adc_to_axis(raw_x, cfg_invert_x);
  //gp_report.y = adc_to_axis(raw_y, cfg_invert_y);
  gp_report.x = adc_to_axis(raw_x, joy_x_center, cfg_invert_x);
  gp_report.y = adc_to_axis(raw_y, joy_y_center, cfg_invert_y);
  if (gp_report.x != 0 || gp_report.y != 0) last_activity_ms = millis();

  gp_report.z   = 0;
  gp_report.rz  = 0;
  gp_report.rx  = 0;
  gp_report.ry  = 0;
  gp_report.hat = 0;

  uint32_t buttons = 0;
  for (int i = 0; i < NUM_BUTTONS; i++)
    if (btn_state[i] == btn_active_lvl[i]) buttons |= (1UL << i);
  gp_report.buttons = buttons;

  if (ble_connected) blegamepad.report(&gp_report);
  if (usb_ready)     usb_hid.sendReport(0, &gp_report, sizeof(gp_report));

  update_joy_cursor_state(gp_report.x, gp_report.y);

  delay(20);
}