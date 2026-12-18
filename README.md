# Spisal OS AI 3.1 — M5StickS3

Voice-first AI firmware for M5StickS3 (ESP32-S3-PICO-1-N8R8, 8 MB Flash + 8 MB PSRAM).

## What is new in 3.1

- Uses the StickS3's built-in MEMS microphone through the official M5Unified microphone API.
- Press the device's **B button** to record a five-second voice prompt.
- The device builds a WAV recording and sends it to Groq Whisper over verified HTTPS.
- The recognized Russian text is sent from the device to the selected Groq chat model.
- The recognized text and AI answer are rendered on the M5StickS3 display.
- The phone web panel can also start device-side recording or send a text prompt.
- Groq API key and model IDs are stored in the device's Preferences/NVS, not compiled into firmware.
- The device remains a Wi-Fi client; it does not create its own access point.

## First-time setup

1. Open `include/neterr_config.h`.
2. Set `NETERR_WIFI_SSID` and `NETERR_WIFI_PASSWORD` to the exact name and password of your phone's 2.4 GHz hotspot.
3. Build and flash the firmware.
4. Connect the phone to the same hotspot.
5. Open the IP address shown on the M5StickS3 screen (or try `http://spisal.local`).
6. In **GROQ API SETTINGS**, enter your Groq API key, choose model IDs available to your account, and press **SAVE TO STICK**.
7. Press **TEST GROQ**. Then press the B button on the device to speak.

Do not commit real hotspot credentials or API keys to this public repository. The Groq key is entered through the local device page and saved in NVS. Use the page only on a trusted local Wi-Fi network.

## Groq endpoints

- Speech-to-text: `POST https://api.groq.com/openai/v1/audio/transcriptions`
- Chat: `POST https://api.groq.com/openai/v1/chat/completions`
- Connectivity test: `GET https://api.groq.com/openai/v1/models`

The firmware uses the ESP32 built-in trusted certificate bundle for HTTPS validation. Default models are `whisper-large-v3-turbo` and `openai/gpt-oss-20b`; both can be changed in the device web panel.

## Build

GitHub Actions builds the M5StickS3 firmware for every push to `main`.

Local build:

    python -m pip install platformio
    pio run -e m5stack-sticks3

The output application binary is:

    .pio/build/m5stack-sticks3/firmware.bin

## Notes

- The M5StickS3 microphone and speaker share the audio codec path; the firmware stops the speaker before recording.
- Voice capture is five seconds at 16 kHz, mono, 16-bit PCM.
- The phone must remain connected to the same hotspot as the M5StickS3.
- HTTP local control is intended for a trusted private hotspot. The Groq API connection itself uses HTTPS with certificate validation.
- If Groq returns 401, verify the key; 403 means model access is unavailable; 429 indicates a quota or rate limit.
