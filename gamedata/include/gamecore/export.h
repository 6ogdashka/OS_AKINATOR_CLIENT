#pragma once

// Макрос экспорта символов динамической библиотеки gamecore.
// При сборке самой библиотеки (GAMECORE_BUILD) — dllexport / visibility(default);
// при использовании снаружи — dllimport (Windows) / обычная видимость (остальные).

#if defined(_WIN32)
  #if defined(GAMECORE_BUILD)
    #define GAMECORE_EXPORT __declspec(dllexport)
  #else
    #define GAMECORE_EXPORT __declspec(dllimport)
  #endif
#else
  #define GAMECORE_EXPORT __attribute__((visibility("default")))
#endif
