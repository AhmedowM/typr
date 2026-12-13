#ifndef TYPR_EXPORT_H
#define TYPR_EXPORT_H

#if defined(TYPR_STATIC)
  #define TYPR_API
#elif defined(_WIN32) || defined(__CYGWIN__)
  #if defined(TYPR_BUILDING_DLL)
    #define TYPR_API __declspec(dllexport)
  #else
    #define TYPR_API __declspec(dllimport)
  #endif
#elif defined(__GNUC__) && __GNUC__ >= 4
  #define TYPR_API __attribute__((visibility("default")))
#else
  #define TYPR_API
#endif

#endif // TYPR_EXPORT_H
