# NetErrror OS 2.0 — M5StickS3

A clean rebuild for M5StickS3. The device is a Wi-Fi **client only**: it joins an existing phone hotspot/router and never creates its own AP.

## Configure Wi-Fi

Edit `include/neterr_config.h` and set `NETERR_WIFI_SSID` and `NETERR_WIFI_PASSWORD` to the exact phone-hotspot/router credentials. Do not commit real credentials to a public repository.

After flashing, the display shows the assigned IP. Open `http://<device-ip>/` on a phone connected to the same network. mDNS is also started as `http://neterror.local/` where supported.

## AI and phone features

The phone panel provides:
- OpenAI-compatible chat-completions endpoint and model configuration.
- API key kept in the current browser session (not sent to or stored by the ESP32).
- Photo selection/camera capture and vision requests.
- Browser speech recognition when the browser supports it.
- Conversation text memory in the browser and image/caption memory for follow-up prompts.
- Sending the final answer to the M5StickS3 display.

The AI request is sent from the phone browser directly to the configured provider. The provider must allow browser CORS and support the selected model's image input. A valid provider key/authorization may be required.

**Microphone limitation:** browser speech recognition is browser-dependent and may require a secure context. The device-hosted panel uses local HTTP, so some Android browsers may block microphone access. Text and photo upload remain available; use a browser that explicitly permits speech recognition on local network pages or a trusted HTTPS companion frontend.

## Build

GitHub Actions builds `.pio/build/m5stack-sticks3/firmware.bin`. Local build:

```bash
python -m pip install platformio
pio run -e m5stack-sticks3
```

Flash only the M5StickS3 build. Use a data-capable USB cable and enter download mode before flashing.
