#pragma once
#include <cstdint>
#include "ColorMap.hpp"
#include <TFT_eSPI.h>

ColorMap::ColorMap(TFT_eSPI& tft) : tft(tft) {
    reset(TFT_BLACK);
}

ColorMap::~ColorMap() {
    // No dynamic memory to free, so nothing needed here
}

void ColorMap::reset(Color initialColor) {
    mapSize = 1;
    colorMap[0] = initialColor;
}

void ColorMap::initializeToMimicBaseExampleColorMap() {
    /*
      Mimics map colour logic from this example:
        https://github.com/Bodmer/TFT_eSPI/blob/master/examples/Generic/Julia_Set/Julia_Set.ino
      That was in turn based on this:
        https://github.com/OpenHDZ/Arduino-experimentation     
      That map color logic could be reduced to this:
      uint16_t col;
        if (i <= 170) {
            col = tft.color565(255, map(i,85,170,255,0), 0);
        } else {
            col = tft.color565(map(i,171,255,255,0),0,0);
        }
        return col;
    */
    // if (i <= 170) { col = tft.color565(255, map(i,85,170,255,0), 0); }
    // Omite el mapeo de 0 a 85... pero así es como estaba
    // En realidad eso causaba que en 0 empezara en 254, (510, pero color565 luego hacía una mascara)
    // bajando hasta 2 en el 84, saltando de golpe a 255 en el 85, para acabar bajando hasta 0 en el 170 
    reset(tft.color565(255, 254, 0));
    addGradientTo(tft.color565(255, 2, 0), 84);
    addGradientTo(tft.color565(255, 255, 0), 1);
    addGradientTo(tft.color565(255, 0, 0), 85);
    // } else { col = tft.color565(map(i,171,255,255,0),0,0); }
    addGradientTo(tft.color565(0, 0, 0), 85);
}

void ColorMap::addGradientTo(Color targetColor, uint16_t steps) {
    if (mapSize + steps > sizeof(colorMap) / sizeof(Color)) {
        tft.fillScreen(TFT_BLACK);
        tft.setTextColor(TFT_BLUE, TFT_BLUE);
        tft.drawString(String("Not enough space to add the gradient"), 0, 0, 2);
        delay(2000);
        return;
    }
    Color lastColor = colorMap[mapSize - 1];
    for (uint16_t i = 1; i <= steps; ++i) {
        uint8_t r = ((lastColor >> 11) & 0x1F) + (((targetColor >> 11) & 0x1F) - ((lastColor >> 11) & 0x1F)) * i / steps;
        uint8_t g = ((lastColor >> 5) & 0x3F) + (((targetColor >> 5) & 0x3F) - ((lastColor >> 5) & 0x3F)) * i / steps;
        uint8_t b = (lastColor & 0x1F) + ((targetColor & 0x1F) - (lastColor & 0x1F)) * i / steps;
        colorMap[mapSize++] = (r << 11) | (g << 5) | b;
    }
}
void ColorMap::addGradientToCloseLoop(uint16_t steps) {
    addGradientTo(colorMap[0], steps);
}

ColorMap::Color ColorMap::getColor(uint16_t index) const {
    return colorMap[index % mapSize];
};
