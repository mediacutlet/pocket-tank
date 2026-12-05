# Community ports

This repo supports the four Waveshare AMOLED boards in the
[README](../README.md), to keep the project small while it is young. Other
people have put the tank on other hardware. Their ports live in their own
forks. They are not built or tested here, and they may lag behind this repo.

- [knoopx](https://github.com/knoopx) ported it to the Waveshare
  **ESP32-P4-WIFI6-Touch-LCD-4B** (4-inch 720×720 MIPI-DSI panel, GT911
  touch, ES8311 audio) in [their fork](https://github.com/knoopx/pocket-tank).
  It needs ESP-IDF 5.5.
  [Pull request #5](https://github.com/mediacutlet/pocket-tank/pull/5) has
  the details.
- [lmoiseichuk](https://github.com/lmoiseichuk) ported it to the 2.8-inch
  **ES3C28P "cheap yellow display"** (ESP32-S3, 320×240 ILI9341 IPS panel,
  FT6336 touch, ES8311 audio), with every page laid out for the smaller
  screen, in [their fork](https://github.com/lmoiseichuk/pocket-tank-cyd).
  [Pull request #10](https://github.com/mediacutlet/pocket-tank/pull/10) has
  the details.
- [kruzen510](https://github.com/kruzen510) ported it to the Waveshare
  **ESP32-S3-Touch-LCD-1.69** (240×280 ST7789V2 panel, CST816T touch, no
  sound) in
  [their fork](https://github.com/kruzen510/pocket-tank/tree/port/waveshare-lcd169).
  It is based on v0.2.0 and built with ESP-IDF 6.
  [Pull request #14](https://github.com/mediacutlet/pocket-tank/pull/14) has
  the details.
- [HaikuZen](https://github.com/HaikuZen) ported it to the Freenove
  **FNK0115** (4.3-inch and 5-inch 800×480 IPS, GT911 touch, ES8311 audio;
  experimental) and the Elecrow **CrowPanel Advanced** 7-inch and 10.1-inch
  (ESP32-P4, 1024×600) in
  [their fork](https://github.com/HaikuZen/pocket-tank/tree/advance-p4-support).
  The CrowPanel needs ESP-IDF 5.4.1.
  [Issue #43](https://github.com/mediacutlet/pocket-tank/issues/43) has
  the details.
- [ClingYang](https://github.com/ClingYang) ported it to the **LCKFB SZPI
  ESP32-S3 N16R8** (320×240 ST7789 LCD, FT5x06 touch) with a **Simplified
  Chinese UI**, in
  [their fork](https://github.com/ClingYang/pocket-tank-szpi-zh). It is
  based on v0.4.1 and built with ESP-IDF 6.0.2; the fork has firmware
  releases and a Chinese operation manual.
  [Pull request #42](https://github.com/mediacutlet/pocket-tank/pull/42) has
  the details.

Made a port? Open an issue with the board, the fork and the branch, and we
will add it here. [CONTRIBUTING.md](../CONTRIBUTING.md) has the rest.
