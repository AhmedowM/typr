/**
 * @file export.h
 * @brief Symbol visibility and shared-library export macros for libtypr.
 */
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

#if defined(_MSC_VER)
  #define TYPR_MSVC_WARNING_PUSH      __pragma(warning(push))
  #define TYPR_MSVC_WARNING_POP       __pragma(warning(pop))
  #define TYPR_MSVC_DISABLE_DLL_WARN  __pragma(warning(disable : 4251 4275))
#else
  #define TYPR_MSVC_WARNING_PUSH
  #define TYPR_MSVC_WARNING_POP
  #define TYPR_MSVC_DISABLE_DLL_WARN
#endif

#endif // TYPR_EXPORT_H
