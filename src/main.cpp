#include <Arduino.h>
// Julia Fractal set in C optimized by using fixed-point arithmetic (Q40.24), tested on ESP32C3 (supermini)
// We use 24 bits for the fractional part, as using Q16.16 works ok for small zoom levels but shows artifacts at highest ones.
// Trying to use Q8.24 with int32_t shows a bad behavior, it seems to give not enouth space for the 'whole' part.
// So we use Q40.24 with int64_t, which avoids this artifacts and does not imposes a very big overhead (1% at 0.50 zoom level,
// 0.16% at 1.12 zoom level)
//
// Initially based on TFT_eSPI library example (which used floating point calculations) here:
//   https://github.com/Bodmer/TFT_eSPI/blob/master/examples/Generic/Julia_Set/Julia_Set.ino
// That was in turn based on sketch here:
//   https://github.com/OpenHDZ/Arduino-experimentation
//
// For a 320x240 display, the compared benchmark are show here:
//    Zoom    Original (floating point)      This (fixed-point)
//    0.50            4.4s                        1.3s
//    1.12           14.7s                        1.9s

#include <TFT_eSPI.h>       // Hardware-specific library

TFT_eSPI tft = TFT_eSPI();  // Invoke custom library

const uint16_t MAX_ITER = 255; // Nombre de couleurs (0..255)

static int WIDTH;
static int HEIGHT;

typedef uint16_t colorFunction(uint16_t);

// We’ll use the Q40.24 fixed‑point format (64‑bit) instead of Q16.16 (32‑bit).
// It’s about 5% slower at 100% zoom, but provides much higher precision and avoids artifacts at deep zoom levels.
typedef int64_t fixed;
#define FIX_SHIFT   24
#define FIX_ONE     (1 << FIX_SHIFT)
static inline fixed float_to_fixed(float x) {
  return (fixed)(x * (float)FIX_ONE);
}
static inline fixed fixed_mul(fixed a, fixed b) {
  // Even if 'fixed' is int64_t, a and b will be always small enought not to have its product overflowing a int64_t.
  // On the other side, we keep here the casting to int64_t just in case we want to try choosing int32_t for 'fixed' instead of int64_t
  return (fixed)(((int64_t)a * (int64_t)b) >> FIX_SHIFT);
}

#define X_MIN   float_to_fixed(-1.5)
#define X_MAX   float_to_fixed( 1.5)
#define Y_MIN   float_to_fixed(-1.0)
#define Y_MAX   float_to_fixed( 1.0)

static float zoom = 0.5;

/* 
  Dessine une fractale de Julia
 */

void draw_Julia_conPuntoFijo(float fc_r, float fc_i, float zoom, colorFunction *fColor) {
    fixed c_r = float_to_fixed(fc_r);
    fixed c_i = float_to_fixed(fc_i);
    fixed fzoom = float_to_fixed(zoom);

    fixed half = float_to_fixed(0.5);
    fixed one  = float_to_fixed(1.0);
    fixed one_five = float_to_fixed(1.5);

    fixed denom_x = fixed_mul(half, fixed_mul(fzoom, float_to_fixed(WIDTH)));
    fixed denom_y = fixed_mul(half, fixed_mul(fzoom, float_to_fixed(HEIGHT)));

    fixed fyInicial = float_to_fixed(HEIGHT/2 - 1);
    fixed fx = -FIX_ONE;
    for(int x = WIDTH/2 - 1; x >= 0; x--, fx-=FIX_ONE) {
        // fixed fy = float_to_fixed(y - HEIGHT/2);
        fixed fy = fyInicial;
        for (int y = HEIGHT-1; y >= 0; y--, fy-=FIX_ONE) {
            // x0 = 1.5 * (x - W/2) / (0.5 * zoom * W)
            fixed x0 = fixed_mul(one_five, fx);
            x0 = ( (int64_t)x0 << FIX_SHIFT ) / denom_x;
            // y0 = 1.0 * (y - H/2) / (0.5 * zoom * H)
            fixed y0 = fixed_mul(one, fy);
            y0 = ( (int64_t)y0 << FIX_SHIFT ) / denom_y;
            fixed zx = x0;
            fixed zy = y0;
            uint16_t iter;
            for (iter = 0; iter < MAX_ITER; ++iter) {
                fixed zx2 = fixed_mul(zx, zx);
                fixed zy2 = fixed_mul(zy, zy);
                if (zx2 + zy2 > (4 << FIX_SHIFT)) break;
                fixed zxy = fixed_mul(zx, zy);
                fixed new_zx = zx2 - zy2 + c_r;
                fixed new_zy = (zxy << 1) + c_i;
                zx = new_zx;
                zy = new_zy;
            }
            uint32_t col = fColor(iter);
            tft.drawPixel(x, y, col);
            tft.drawPixel(WIDTH - x - 1, HEIGHT - y - 1, col);
        }
    }
}

uint16_t fColEjemploOriginal(uint16_t i){
  uint16_t col;
  if (i <= 170) {
    // Omite el mapeo de 0 a 85... pero así es como estaba
    col = tft.color565(255, map(i,85,170,255,0), 0);
  } else {
    col = tft.color565(map(i,171,255,255,0),0,0);
  }
  return col;
}

uint16_t fColor1(uint16_t i){
  uint16_t col;
  if (i <= 85) {
    col = tft.color565(255,map(i,0,85,255,0),0);
  } else if (i <= 170) {
    col = tft.color565(map(i,85,170,255,0),map(i,85,170,0,255),map(i,85,170,0,255));
  } else {
    col = tft.color565(map(i,171,255,0,255),map(i,171,255,255,0),0);
  }
  return col;
}

/* Fonction setup */
void setup() {
/* Initialise l'écran LCD */
  tft.begin();
  WIDTH = tft.height();
  HEIGHT = tft.width();
  tft.setRotation(3);
  tft.fillScreen(TFT_BLACK);
  tft.setFreeFont(&FreeMono9pt7b);
  ledcAttach(TFT_BL, 5000, 8);  // Frecuencia 5 kHz, resolución 8 bits (0–255)
  ledcWrite(TFT_BL, 50);
 
}

/* Fonction loop() */
void loop() {
  // colorFunction *fColor[] = {fColEjemploOriginal, fColor1}; 
  colorFunction *fColor[] = {fColEjemploOriginal}; 
  size_t numFuncionesColor = sizeof(fColor) / sizeof(fColor[0]);

  for (int c=0; c<numFuncionesColor; c++) {
    /* Dessine la fractale */
    unsigned long t0 = millis();
    draw_Julia_conPuntoFijo(-0.8, +0.156, zoom, fColor[c]);
    unsigned long t = millis() - t0;
    tft.setCursor(0,15);
    tft.setTextColor(TFT_BLUE, TFT_BLUE); // Do not plot the background colour
    tft.drawString(String(" Zoom = ") + zoom, 0, 0, 2);  // Draw text using font 2
    tft.drawString(String(" t = ") + t + " ms", 0, 16, 2);
    //delay(500);  
  }
  
  zoom *= 1.5;
  if (zoom > 100) zoom = 0.5;
}
