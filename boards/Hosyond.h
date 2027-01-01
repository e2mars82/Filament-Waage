#pragma once
// Native USB CDC is used for diagnostics; the 35P HX711 uses the P3 expansion header.
#ifdef PANEL35
constexpr int PIN_TFT_BL=41, PIN_TOUCH_IRQ=47, TOUCH_RST_PIN=48;
constexpr int PIN_I2C_SDA=38, PIN_I2C_SCL=39, PIN_BATTERY_ADC=8;
// P3: GPIO45 is a VDD_SPI strapping pin; verify cold boot with HX711 attached.
// GPIO46 is also a strapping pin. Do not write eFuses from firmware.
constexpr int PIN_HX711_DOUT=45, PIN_HX711_SCK=46;
constexpr int SD_CLK_PIN=5, SD_CMD_PIN=4, SD_D0_PIN=6, LED_PIN_RGB=40;
constexpr int AUDIO_MCLK=17, AUDIO_BCLK=18, AUDIO_WS=21, AUDIO_DATA=15;
#else
constexpr int PIN_TFT_CS=10, PIN_TFT_DC=46;
constexpr int PIN_TFT_BL=45, PIN_TOUCH_IRQ=17, TOUCH_RST_PIN=18;
constexpr int PIN_I2C_SDA=16, PIN_I2C_SCL=15, PIN_BATTERY_ADC=9;
constexpr int PIN_HX711_DOUT=14, PIN_HX711_SCK=21;
constexpr int SD_CLK_PIN=38, SD_CMD_PIN=40, SD_D0_PIN=39, LED_PIN_RGB=42;
constexpr int AUDIO_MCLK=4, AUDIO_BCLK=5, AUDIO_WS=7, AUDIO_DATA=8; // ES8311 DSDIN, GPIO6 ist ASDOUT
#endif
constexpr int AUDIO_ENABLE=1;
constexpr bool ENABLE_PN532_RESET=false;
constexpr int PN532_RESET_PIN=-1;
