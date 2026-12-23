#if defined(_WIN32)
#  define DYNHELPER_CALL __cdecl
#  define DYNHELPER_EXPORT __declspec(dllexport)
#else
#  define DYNHELPER_CALL
#  define DYNHELPER_EXPORT __attribute__((visibility("default")))
#endif

extern "C" DYNHELPER_EXPORT const char* DYNHELPER_CALL helper_answer_text(int isYes)
{
    return isYes ? "\xD0\x94\xD0\xB0" : "\xD0\x9D\xD0\xB5\xD1\x82";
}
