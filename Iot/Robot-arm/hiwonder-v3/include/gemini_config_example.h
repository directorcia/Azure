#ifndef GEMINI_CONFIG_H
#define GEMINI_CONFIG_H

// Copy this file to gemini_config.h in this same folder, then replace
// YOUR_GEMINI_API_KEY. src/main.cpp includes gemini_config.h, and that
// real file is gitignored. Do not commit API keys.
//
// Names consumed by src/main.cpp:
//   GEMINI_URL      full HTTPS generateContent URL, including the model
//   GEMINI_API_KEY  sent as the x-goog-api-key header
//
// The firmware refuses the call while the key is still YOUR_GEMINI_API_KEY.
// The URL below is Google's public Generative Language endpoint. Change the
// model path only if the key is allowed to call a different model.

const char *GEMINI_URL = "https://generativelanguage.googleapis.com/v1beta/models/gemini-flash-latest:generateContent";
const char *GEMINI_API_KEY = "YOUR_GEMINI_API_KEY";

#endif
