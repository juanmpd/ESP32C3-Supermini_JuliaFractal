#include <Arduino.h>
// Julia Fractal set in C optimized by using fixed-point arithmetic (Q16.24), tested on ESP32C3 (supermini)
// We use 24 bits for the fractional part, as using Q16.16 works ok for small zoom levels but shows artifacts at highest ones.
// Trying to use Q8.24 with int32_t shows a bad behavior, it seems to give not enouth space for the 'whole' part.
// So we need Q16.24 which requires int64_t (from which we can not use the upper 24 bits, as they are to be lost during
// shifting operations). With that, those artifacts are avoided. Furthermore, changing from int32_t to int64 does not imposes
// a so big overhead (1% at 0.50 zoom level, 16% at 1.12 zoom level)
//
// Initially based on TFT_eSPI library example (which used floating point calculations) here:
//   https://github.com/Bodmer/TFT_eSPI/blob/master/examples/Generic/Julia_Set/Julia_Set.ino
// That was in turn based on sketch here:
//   https://github.com/OpenHDZ/Arduino-experimentation
//
// For a 320x240 display, the compared benchmark are show here:
//    Zoom    Original (floating point)      This (fixed-point + Double buffer)
//    0.50            4.4s                        0.26s
//    1.12           14.7s                        0.89s

#include <TFT_eSPI.h>       // Hardware-specific library

TFT_eSPI tft = TFT_eSPI();  // Invoke custom library
static int WIDTH;
static int HEIGHT;
uint16_t *DISPLAY_BUFFER;

//
// FIXED POINT ARITHMETIC SUPPORT -----------------------------------------------------------
//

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

//
// COLOUR FUNCTIONS -------------------------------------------------------------------------
//

typedef uint16_t colorFunction(uint8_t);

uint16_t fColEjemploOriginal(uint8_t i){
  uint16_t col;
  if (i <= 170) {
    // Omite el mapeo de 0 a 85... pero así es como estaba
    col = tft.color565(255, map(i,85,170,255,0), 0);
  } else {
    col = tft.color565(map(i,171,255,255,0),0,0);
  }
  return col;
}

uint16_t fColor1(uint8_t i){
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

//
// COMPUTING JULIA FRACTAL ------------------------------------------------------------------
//

uint8_t *JULIA_BUFFER;
void computeJuliaWithFixedPoint(float fc_r, float fc_i, float zoom) {
    fixed c_r = float_to_fixed(fc_r);
    fixed c_i = float_to_fixed(fc_i);
    fixed fzoom = float_to_fixed(zoom);

    fixed half = float_to_fixed(0.5);
    fixed one  = float_to_fixed(1.0);
    fixed one_five = float_to_fixed(1.5);

    fixed denom_x = fixed_mul(half, fixed_mul(fzoom, float_to_fixed(WIDTH)));
    fixed denom_y = fixed_mul(half, fixed_mul(fzoom, float_to_fixed(HEIGHT)));

    uint8_t *pPoint = JULIA_BUFFER;
    uint8_t *pSymetricalPoint = JULIA_BUFFER + WIDTH*HEIGHT - 1;
    
    /*
    #define Y_MIN   float_to_fixed(-1.5)
    #define Y_MAX   float_to_fixed( 1.5)
    #define X_MIN   float_to_fixed(-1.0)
    #define X_MAX   float_to_fixed( 1.0)
    */
    fixed x0Delta = fixed_mul(one_five, FIX_ONE);
    fixed y0Delta = fixed_mul(one, FIX_ONE);

    fixed fxInicial = float_to_fixed(WIDTH/2 - 1);
    fixed x0Inicial = fixed_mul(one_five, fxInicial);
    
    fixed fyInicial = float_to_fixed(HEIGHT/2 - 1);
    fixed y0Inicial = fixed_mul(one, fyInicial);

    fixed y0 = y0Inicial;
    for (int y = HEIGHT/2 - 1; y >= 0; y--, y0 -= y0Delta) {
        fixed x0 = x0Inicial;
        for(int x = WIDTH - 1; x >= 0; x--, x0 -= x0Delta) {
            // x0 = 1.5 * (x - W/2) / (0.5 * zoom * W)
            // y0 = 1.0 * (y - H/2) / (0.5 * zoom * H)
            fixed zx = ( (int64_t)x0 << FIX_SHIFT ) / denom_x;
            fixed zy = ( (int64_t)y0 << FIX_SHIFT ) / denom_y;
            uint8_t iter;
            for (iter = 0; iter < 255; ++iter) {
                fixed zx2 = fixed_mul(zx, zx);
                fixed zy2 = fixed_mul(zy, zy);
                if (zx2 + zy2 > (4 << FIX_SHIFT)) break;
                fixed zxy = fixed_mul(zx, zy);
                fixed new_zx = zx2 - zy2 + c_r;
                fixed new_zy = (zxy << 1) + c_i;
                zx = new_zx;
                zy = new_zy;
            }
            *pPoint++ = *pSymetricalPoint-- = iter;
            /* For debugging
            uint16_t col = fColEjemploOriginal(iter);
            tft.drawPixel(x, y+HEIGHT/2, col);
            tft.drawPixel(WIDTH - x - 1, HEIGHT - y -HEIGHT/2 - 1, col);
            */
        }
    }
}

void dumpJuliaBufferToDisplay(colorFunction *fColor, uint8_t offset = 0) {
  uint16_t *pDisplayBuffer = DISPLAY_BUFFER;
  uint8_t *pJuliaBuffer = JULIA_BUFFER;
  for (int i=WIDTH*HEIGHT; i>0; i--) {
    *pDisplayBuffer++ = fColor((offset+*pJuliaBuffer++));
  }
  tft.pushImage(0, 0, WIDTH, HEIGHT, DISPLAY_BUFFER);
}

//
// INITIAL SETUP AND LOOP BODY --------------------------------------------------------------
// 

void setup() {
  // TFT initialization
  tft.begin();
  WIDTH = tft.height();
  HEIGHT = tft.width();
  tft.setSwapBytes(true);
  tft.setRotation(3);
  tft.fillScreen(TFT_BLACK);
  ledcAttach(TFT_BL, 5000, 8);  // Frecuencia 5 kHz, resolución 8 bits (0–255)
  ledcWrite(TFT_BL, 50);        // 0-255 Brightness value for the display

  // Memory allocation. First bigger block, to try to minimize the risk of 
  // not succeeding due to memory fragmentation preventing it.
  int dispBufferSize = WIDTH * HEIGHT * sizeof(uint16_t);
  int juliaBufferSize = WIDTH * HEIGHT * sizeof(uint8_t);
  DISPLAY_BUFFER = (uint16_t*) malloc(dispBufferSize);
  JULIA_BUFFER = (uint8_t*) malloc(juliaBufferSize); 
  if (!DISPLAY_BUFFER || !JULIA_BUFFER) {
    // Memory could not be allocated. Maybe it is fragmented
    tft.setTextColor(TFT_BLUE, TFT_BLUE); // Do not plot the background colour
    tft.drawString("Could not allocate memory", 0, 0, 2);  // Draw text using font 2
    tft.drawString(String("Free heap: ") + ESP.getFreeHeap(), 0, 16, 2);
  } else {
    memset(DISPLAY_BUFFER, 0, dispBufferSize);
    memset(JULIA_BUFFER, 0, juliaBufferSize);
  }
}

static float zoom = 0.5;
void loop() {
  if (!DISPLAY_BUFFER || !JULIA_BUFFER) {
    // Memory could not be allocated. Maybe it is fragmented
    delay(100000);  // We'll actually be stuck in the loop here, so this delay is only not to have the CPU working too much...
  }

  // Draw Julia Fractal
  unsigned long t0 = millis();
  computeJuliaWithFixedPoint(-0.8, +0.156, zoom);
  unsigned long t = millis() - t0;

  // colorFunction *fColor[] = {fColEjemploOriginal, fColor1}; 
  colorFunction *fColor[] = {fColEjemploOriginal}; 
  size_t numFuncionesColor = sizeof(fColor) / sizeof(fColor[0]);

  for (int c=0; c<numFuncionesColor; c++) {
    for (int offset=0; offset<=255; offset++){
      dumpJuliaBufferToDisplay(fColor[c], offset);
    }
    tft.setTextColor(TFT_BLUE, TFT_BLUE); // Do not plot the background colour
    tft.drawString(String(" Zoom = ") + zoom, 0, 0, 2);  // Draw text using font 2
    tft.drawString(String(" t = ") + t + " ms", 0, 16, 2);
  }

  zoom *= 1.5;
  if (zoom > 100) zoom = 0.5;
}
