# ESP_VideoRecorder

Browser-controlled video and photo recorder for an AI Thinker ESP32-CAM. The sketch streams MJPEG over Wi-Fi, saves still JPEG photos, and records AVI files containing MJPEG frames to a microSD card.

## Hardware and software

- AI Thinker ESP32-CAM board with compatible camera sensor
- microSD card
- Arduino IDE with Espressif's ESP32 board package
- PSRAM enabled for resolutions above CIF
- Stable 5 V power supply

The sketch uses the AI Thinker camera pin map and starts at VGA (640 × 480). It prints whether PSRAM is detected in Serial Monitor at boot.

## Configure and upload

1. Download `ESP_VideoRecorder.ino` and open it in Arduino IDE.
2. Replace the Wi-Fi placeholders in the sketch with your local 2.4 GHz network credentials. Set an access point password of at least 8 characters. Do not commit real credentials to a public repository.
3. Select **AI Thinker ESP32-CAM** under **Tools → Board**. Enable PSRAM under **Tools** if that option is shown.
4. Select the correct serial port and upload the sketch.
5. Open **Tools → Serial Monitor** at **115200 baud**, then reset the camera. Open the IP address printed there in a browser, for example `http://192.168.1.9`.

The sketch uses static IP `192.168.1.9`, gateway `192.168.1.1`, subnet `255.255.255.0`. Adjust these values in the sketch if your router uses a different subnet or the address is already in use. If router connection fails, the camera starts its `SimonCam` access point; connect to it and open the AP IP printed in Serial Monitor.

## Web controls

- **START / STOP** starts or pauses the live stream in the page.
- **QVGA, VGA, SVGA, HD** changes the camera resolution. The active setting is highlighted. HD is 1280 × 720.
- **Brightness, Contrast, Saturation** sliders adjust from -2 to +2.
- **Gain (manual)** adjusts from 0 to 30. Moving the slider disables automatic gain; select **Automatic gain** to restore it.
- **PHOTO TO SD** saves a JPEG as `PHOTO0001.JPG`, incrementing the number for each photo. The image is also returned to the browser.
- **START RECORDING / STOP RECORDING** saves `VIDEO0001.AVI`, incrementing the number for each recording.
- **VIEW SD FILES** lists saved photos and recordings and provides download links.

## Recording format and behavior

The AVI contains Motion JPEG (MJPEG) video: each camera JPEG frame is stored as one AVI video chunk. It is about 5 frames per second, has no audio, and uses the selected camera resolution. The camera's JPEG quality setting is 12. AVI is a container; the video compression inside it is MJPEG.

Press **STOP RECORDING** to write the AVI index and finalize its headers. A power loss or reset before stopping can leave the current recording incomplete. The recorder briefly creates a temporary index file on the SD card and removes it when finalization succeeds. Recording can make the live stream less smooth because both use the camera.

## Troubleshooting

- If the page says **SD unavailable**, check the microSD card; photo and video saving require it to be detected.
- If capture fails at HD, confirm PSRAM is enabled and try VGA or QVGA.
- For smoother live video, use QVGA or VGA and connect through a strong router Wi-Fi signal.
- If a recording cannot be opened, check that it was stopped cleanly so the AVI index was written.
