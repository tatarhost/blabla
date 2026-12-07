# Spisal OS 3.0 — M5StickS3

A clean firmware rebuild for the M5StickS3 (ESP32-S3).

## Network mode

The stick is Wi-Fi station/client only. It joins the phone's existing hotspot or a router and never creates its own Wi-Fi access point.

1. Edit include/neterr_config.h.
2. Set NETERR_WIFI_SSID and NETERR_WIFI_PASSWORD to the phone hotspot credentials.
3. Build and flash the firmware.
4. The stick screen shows its assigned IP.
5. Connect the phone to the same hotspot and open the device IP in the browser. mDNS may also work at spisal.local.

Do not commit real hotspot credentials to a public repository.

## AI features

The phone panel connects to the official Groq HTTPS API:
- Chat completions with a configurable text model.
- Phone photo upload and vision analysis.
- Voice recording with MediaRecorder and transcription through Groq Whisper.
- AI answers are sent to the M5StickS3 display.
- Browser-side memory stores recent questions, answers, and compressed images for later context.
- The API key is kept in the current browser tab's sessionStorage, not compiled into firmware or committed to Git.
- The API test checks the models endpoint and verifies the configured model IDs.

## Microphone note

Browser microphone capture requires a secure context and browser permission. A page served from a local http device address may not be treated as secure by some browsers. If microphone capture is blocked, use the phone keyboard's built-in voice dictation. Text and photo input remain available on the local panel.

## Troubleshooting

- 401: check the Groq API key.
- 403: check model access.
- 429: rate limit or quota reached.
- Network/CORS error: check internet access and browser access to the Groq API.
- Model not found: use a model ID returned by the API model list.

## Build

GitHub Actions builds .pio/build/m5stack-sticks3/firmware.bin.

Local build:

    python -m pip install platformio
    pio run -e m5stack-sticks3

The build target is m5stack-sticks3 with 8 MB flash and OPI PSRAM configuration.