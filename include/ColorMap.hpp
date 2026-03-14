#pragma once
#include <cstdint>
#include <TFT_eSPI.h>

class ColorMap {
public:
    using Color = uint16_t; // Assuming 16-bit color representation (e.g., RGB565)
    ColorMap(TFT_eSPI& tft);
    virtual ~ColorMap();

    void reset(Color initialColor);
    virtual void initializeToMimicBaseExampleColorMap();
    void addGradientTo(Color targetColor, uint16_t steps);
    void addGradientToCloseLoop(uint16_t steps);
    virtual Color getColor(uint16_t index) const;
    uint16_t getMapSize() const { return mapSize; }

protected:
    uint16_t mapSize;
    Color colorMap[1024];
    TFT_eSPI& tft;
};