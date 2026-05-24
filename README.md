# PoC: Julia Set fractal real-time generation on ESP32-C3 SuperMini using fixed-point arithmetic

This is a simple demo based on Julia set fractal, just done for the fun and challenge of it.

[![Demo del fractal](./julia.jpg)](julia.mp4)

I purchased an ESP32-C3 Supermini and a ST7789V display, just because they were so cheap I found it funny to have them to play with.

I've chosen the pin assignment so I can kind of plug-and-play the display directly over the microcontroller on a protoboard without any cables at all. So, I can assemble and disassemble it quite quickly.

As for TFT library I have used TFT_eSPI, which has some issues with ESP32-C3 Supermini flavor, but those issues could be solved by reading comments from other people with had previously dealt with them, and incorporating the proper fixes on my own fork. I’m still on the way to have it working with LovyanGFX, but given the use I made of the library in this demo, I doubt that it could add any significant improvement on execution times.

I've programmed it with PioArduino on VisualStudio Code. Arduino is too slow when compiling or uploading, and as an IDE it gives very poor support, nothing compared with VisualStudio Code.

I’m using PioArduino VSCode extension instead of PlatformIO extension, because PlatformIO is still currently based on Arduino Framework 2.x (this I found incidentally while trying to find out why the ESP32-C3 supermini patch for TFT_eSPI worked on Arduino but not on PlatformIO). On the other way, it seems PlatformIO has worse support for ESP latest platforms. Even ESPHome, which I plan to use someday, switched to PioArduino (quote from [https://esphome.io/changelog/2024.12.0/]: "ESPHome has now updated the core ESP32 code to use ESP-IDF 5.1.5. This is a major upgrade and should bring more features, chip support (Most notably the ESP32-C6 that people keep raving on about) and in general more stability. To accommodate this change, ESPHome has moved away from the “official” platformio provided ESP32 platform, and is now using a community fork pioarduino/platform-espressif32 as platformio has decided to stop providing ESP-IDF updates to their platform for Espressif chips.")

About the algorithm itself, it was initially based on the Julia.ino example from TFT_eSPI library. But it was slow, as the ESP32-C3 lacks an FPU (Floating Point Unit), and fractal computations rely on lots of floating-point operations. So, the first thing was optimizing the algorithm by switching to fixed-point arithmetic. At first, I tried using Q16.16 (32-bit fixed-point number format that represents a signed real number using 16 bits for the integer part and 16 bits for the fractional part). That worked well for small zoom levels but showed artifacts at highest ones. Then I tried Q8.24 (still with int32_t), but it showed errors, probably due to 8 bits not being enough for the integer part. Finally, I switched to Q16.24 (using int64_t and not using the upper 24 bits, as they were to be lost during shifting operations). And this switch from int32_t to int64_t turned out not to penalize performance significantly (1% at 0.5 zoom level, 5% at 1.0 zoom level, 16% at 1.12 zoom level), while solving all previous issues.

Another optimization was achieved by using a double-buffer approach to dump the image onto the display. The original algorithm directly painting pixel by pixel on the TFT is slower than computing the fractal image on a byte memory buffer (allowing for 256 different colors), then mapping them into an int16_t memory buffer using a RGB palette and then dumping that buffer into the display. Both applying the RGB palette and dumping then the resulting image into the display is very fast.

With all that, the demo begins by computing in real-time and drawing the Julia fractal at a fixed zoom with different parameters; it is there where the fixed-point optimizations really show its effectiveness. After that, the demo begins and endless loop, where it computes again the fractal, each time with different parameters and then with different zooms, and for each combination it shows the fractal with a cycling rainbow palette; this gives a nice effect, with the image changing very quickly (though fixed-point computations not being involved here).

For a 320x240 display, the compared benchmarks on the ESP32-C3 supermini are shown here:

| Zoom factor | Original (floating point arithmetic) | Fixed‑point + Double buffer |
|------------:|--------------------------------------:|-----------------------------:|
|        0.50 |                                   4.4s |                         0.26s |
|        1.12 |                                  14.7s |                         0.89s |