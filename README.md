<img align="right" src="assets/beacon.png" alt="Dust Beacon concept with three amber lights in the middle of the strip" width="132">

# Dust Beacon

**Making dust visible at a sand yard.**

When a truck tips a load of gravel, people at the bay and in the site office need different information. A worker can glance at three lights on a post. A supervisor can inspect the same moment on a 60-second chart, bookmark a peak and export the readings.

**[Open the interactive dashboard ↗](https://ddds5201314-byte.github.io/Dust-Beacon/)** · [Hardware and firmware](HARDWARE.md)

<br clear="right">

## Try one minute at the loading bay

The dashboard opens at **10:33:49** with a PM10 reading of **66 µg/m³**. The middle three LEDs are amber.

1. **Find a peak.** Click the chart near 10:33:35. Use the arrow keys to inspect nearby readings. Press Enter to mark the selected sample, then choose **Export CSV**.
2. **Compare the signals.** Select **Beacon LEDs**. Switch between green, amber and red to see how position reinforces colour. The preview leaves the recording unchanged.
3. **Try the response.** Select **Spray Now** for a five-second simulation. Select **Stop** to end it early.
4. **Explore the full recording.** Select **Bench replay → Rewind**, then **Play**. The chart follows the most recent minute.

## What the demo shows

| Element | Source |
| --- | --- |
| PM10, PM2.5, temperature and relative humidity | 76 readings from an ESP32 bench session over 150 seconds, sampled about every two seconds |
| Light position | Derived from PM10 using the same switching rules as the hardware. The recorded range of 62–79 µg/m³ stays amber. |
| Yard scene and enclosure | The loading bay is an AI-generated illustration. The enclosure is a Blender render. Neither is a frame from the bench recording. |
| Spray control | A timed interface simulation. The public site has no connection to a camera, relay or water supply. |

The chart shows local time (UTC+8). CSV timestamps use UTC. The export contains all 76 readings, renumbered from one, plus the time each bookmark was made. Bookmarks last until you reload the page.

## Run locally

Download the repository, extract it and open [index.html](index.html) in a current desktop browser. Keep the **assets** folder alongside it. The replay runs offline without a build, login or connected device.

For a local development server, run the following in the project directory and visit [localhost](http://127.0.0.1:8000/).

~~~sh
python3 -m http.server 8000 --bind 127.0.0.1
~~~

## Inside the prototype

- [PM10Nine](firmware/PM10Nine) reads both sensors, drives the LED strip and sends checked data packets over UART.
- [BeaconLAN](firmware/BeaconLAN) receives packets on the camera board and serves a local viewer for a physical prototype.
- [Dashboard](assets/dashboard.js) renders the [recording](assets/recording.js), chart, signal preview and CSV export.
- [Build notes](HARDWARE.md) cover the connections, limits and per-device setup.

The light bands are interaction design settings. They cannot determine safe exposure or compliance with workplace requirements.

*Interaction design and hardware prototype by Ding Shan.*
