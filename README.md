# ESP_VideoRecorder

Arduino sketch for an AI Thinker ESP32-CAM. It provides a browser-based MJPEG stream, camera controls, still photos, and SD-card recording.

## Hardware and software

- AI Thinker ESP32-CAM board and compatible camera module
- microSD card
- Arduino IDE with the Espressif ESP32 boards package
- A stable 5 V power source for the camera board

The sketch uses the AI Thinker camera pin map. It is configured for JPEG and starts at VGA. PSRAM is needed for the larger frame sizes; the Serial Monitor reports whether PSRAM is detected at boot.

## Configure and upload

1. Download `ESP_VideoRecorder.ino` and open it in Arduino IDE.
2. In the sketch, replace the Wi-Fi placeholders with your 2.4 GHz network name and password. Set an access point password of at least 8 characters too. Keep real credentials out of public copies.
3. Select **AI Thinker ESP32-CAM** under **Tools → Board**. Enable PSRAM in **Tools** if that option appears.
4. Select the correct serial port and upload the sketch.
5. Open **Tools → Serial Monitor** at **115200 baud**, then reset the board. Use the IP address printed there in a browser, for example `http://192.168.1.9`.

The sketch configures a static station IP of `192.168.1.9`, gateway `192.168.1.1`, and subnet `255.255.255.0`. Change these in the sketch if your router uses a different network or that address is already in use. If joining the router fails, the camera starts its `SimonCam` access point; connect to that network and open the AP IP printed in Serial Monitor.

## Web controls

- **START / STOP** starts or pauses the live stream in the page.
- **QVGA, VGA, SVGA, HD** changes the camera resolution. The selected size is highlighted. HD is 1280 × 720.
- **Brightness, Contrast, Saturation** adjust from -2 to +2.
- **Gain (manual)** adjusts from 0 to 30. Moving this slider disables automatic gain; select **Automatic gain** to restore it.
- **PHOTO TO SD** saves a JPEG as `PHOTO0001.JPG`, incrementing the number for each photo. The image is also returned to the browser.
- **START RECORDING / STOP RECORDING** saves a raw MJPEG sequence as `VIDEO0001.MJPEG`, incrementing for each recording.
- **VIEW SD FILES** lists saved media and provides download links.

The video file contains JPEG frames concatenated at a target interval of about 5 frames per second. It has no audio and is not an AVI file; playback support varies by player. Recording also makes live streaming less smooth because both use the camera.

## Troubleshooting

- If the page says **SD unavailable**, check the card and format it as FAT32. Photo and video saving require a detected card.
- If capture fails at HD, enable PSRAM and try VGA or QVGA.
- For smoother live video, use QVGA or VGA and connect through a strong router Wi-Fi signal.
- If the stream stops after a resolution change, reload the page. Check Serial Monitor for camera frame errors.
