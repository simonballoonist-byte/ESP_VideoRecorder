# ESP_VideoRecorder

Browser-controlled video and photo recorder for an AI Thinker ESP32-CAM. It streams MJPEG over Wi-Fi, saves still JPEG photos, and records AVI files containing MJPEG frames to microSD.

## Configure and upload

1. Download `ESP_VideoRecorder.ino` and open it in Arduino IDE.
2. Replace the Wi-Fi placeholders with your local 2.4 GHz Wi-Fi name and password. Set an AP password of at least 8 characters. Keep real credentials out of this public repository.
3. Select **AI Thinker ESP32-CAM** under **Tools → Board**. Enable PSRAM under **Tools** if that option is available.
4. Select the serial port and upload the sketch.
5. Open **Tools → Serial Monitor** at **115200 baud**, then reset the board. Open the printed IP in a browser.

The sketch uses static station IP `192.168.1.9`, gateway `192.168.1.1`, and subnet `255.255.255.0`. Adjust these values if your router uses another subnet or the address is already in use.

## Wi-Fi modes

The web page includes **USE ROUTER WI-FI** and **USE CAMERA AP** buttons.

- **USE ROUTER WI-FI** connects to the configured router network. If it cannot connect, the camera automatically starts its SimonCam AP instead.
- **USE CAMERA AP** manually switches to the SimonCam network. Connect your phone or computer to that network and open `http://192.168.4.1`.
- Switching modes drops the current browser connection. Reconnect to the new network before reopening the page.
- On reboot, the camera tries the router first and uses AP mode automatically if that fails.

Change the AP name/password in the sketch if desired. The AP password must be at least 8 characters.

## Camera controls

- **START / STOP** starts or pauses the page’s live stream.
- **QVGA, VGA, SVGA, HD** selects resolution. The active size is highlighted; HD is 1280 × 720.
- Brightness, contrast, and saturation adjust from -2 to +2.
- Manual gain adjusts from 0 to 30. Moving its slider turns automatic gain off; select **Automatic gain** to restore it.
- **PHOTO TO SD** saves a numbered JPEG when an SD card is detected.
- **START RECORDING / STOP RECORDING** saves a numbered AVI containing MJPEG frames, with a target of about 5 fps and no audio. Press Stop to finalize the AVI index and headers; power loss before stopping can leave the current file incomplete.
- **VIEW SD FILES** lists saved media for download.

Recording competes with streaming for camera and SD resources, so the live view may lag. QVGA or VGA is recommended for smoother use.

## Troubleshooting

- **SD unavailable** means photo and video saving cannot run until the card is detected.
- For capture failures at HD, enable PSRAM and try VGA or QVGA.
- If router connection fails, AP fallback starts automatically; connect to SimonCam and use the AP IP printed in Serial Monitor.
