# From a sensor reading to three lights

[Interactive replay](https://ddds5201314-byte.github.io/Dust-Beacon/) · [Back to the project](README.md)

The physical prototype uses two boards. The main ESP32 runs the light display locally. The camera board handles the network and responds to image requests. The public dashboard uses a separate recording and can run with both boards switched off.

~~~mermaid
flowchart LR
  P["SEN0460 · PM10 and PM2.5"] -->|I2C| M["ESP32-EZ"]
  H["SEN0331 · SHT31"] -->|I2C| M
  M -->|GPIO 13| L["Three lights out of nine"]
  M <-->|UART| C["FireBeetle 2 ESP32-S3"]
  V["GC2145 camera"] --> C
  C -->|Local Wi-Fi| D["Local browser"]
~~~

## Signal map

| Source | Destination | Purpose |
| --- | --- | --- |
| SEN0460 and SEN0331 SDA / SCL | ESP32 GPIO 21 / 22 | Shared I²C bus at 100 kHz. The dust sensor uses 0x19. The temperature and humidity probe is checked at 0x45, then 0x44. |
| ESP32 TX 25 | S3 RX 44 | Sample packet |
| S3 TX 43 | ESP32 RX 26 | Reply to the matching packet |
| ESP32 GND | S3 GND | Common signal reference |
| ESP32 GPIO 13 | FIT0612 data input | WS2812 signal. Only three dim pixels light at once. |
| ESP32 GPIO 27 | Unloaded relay diagnostic | Physical USB test only. The web demo cannot drive this pin. |

This map covers signals only. It omits power distribution, protective circuitry and water connections. Keep the atomizer supply disconnected during bench tests. The strip has a 120-pixel frame, with a nine-pixel display window. The firmware brightness cap is a software limit, not a measurement of current.

## Signal behaviour

The main board samples every two seconds. PM10 selects the light group. Temperature and humidity are reported separately, with a checksum check on each SHT31 value.

| Rising PM10 in µg/m³ | Position from data input | Return rule |
| --- | --- | --- |
| Below 50 | Green · 7–9 | Switch to amber at 50 |
| 50–99 | Amber · 4–6 | Return to green below 45 |
| 100 and above | Red · 1–3 | Leave red below 95 |

A five-unit margin prevents repeated colour changes near a boundary. Invalid readings clear the signal. A gap of five seconds without a valid sample also turns it off. The dashboard estimates the indicated position from the data. The serial reply does not verify that a physical LED lit.

## Building the sketches

The desktop replay needs none of these steps. The two Arduino sketches build independently. The reference build used Espressif Arduino core 3.3.12, Adafruit NeoPixel 1.16.0 for the main board, and the FireBeetle 2 ESP32-S3 camera pinout for revision 1.2. Check the hardware revision before using the pin map.

Use an Arduino CLI installation with the Espressif core and NeoPixel library available. From the project root, run these compile-only commands.

~~~sh
arduino-cli compile --fqbn esp32:esp32:esp32:FlashMode=dio,FlashFreq=40,FlashSize=4M,PartitionScheme=default firmware/PM10Nine

python3 tools/prepare_camera.py
arduino-cli compile --fqbn esp32:esp32:dfrobot_firebeetle2_esp32s3:PSRAM=opi,FlashMode=qio,FlashSize=16M,USBMode=hwcdc,CDCOnBoot=cdc,PartitionScheme=default firmware/BeaconLAN
~~~

The Python helper requires OpenSSL. Run it once per new camera in a separate local working copy. It creates a new private key, certificate and session value in the ignored file `firmware/BeaconLAN/LocalIdentity.h`. It refuses to overwrite an existing identity. Keep that file, build output, SSIDs, credentials and raw serial logs private. Never upload a working firmware directory through a web file picker after generating its identity.

## Bench observations

Use 115200 baud on the main board. **V** shows detailed serial traffic, **J** streams JSON and **T** gives a short summary in Chinese. With valid readings, **P** previews green, amber and red for 2.5 seconds each before returning to the sensor reading. **X** pauses the lights and **A** resumes automatic display.

The two boards communicate at 115200 baud, 8N1. Each sample carries a sequence number and a checksum. With no saved router profile, the S3 runs its local access point. The USB command **BCAM LINK** reports the data connection. **BCAM WIFI** displays the local Wi-Fi details and address on the private serial console. Open that address on a computer connected to the board to use the local viewer. Camera frames are requested on demand.

The original paired router client, real device identity, network profiles, camera footage and device backups are excluded. Building these sketches does not provision a router or connect the public website to the hardware.
