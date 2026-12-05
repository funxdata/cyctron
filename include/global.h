#pragma once

#ifdef _WIN32
    #define PATH_SEP "\\"
    #define WEB_ROOT ".\\web"
    #define LIBARY_DIR ".\\libary"
    #define FFI_EXT ".dll"
#elif __APPLE__
    #define PATH_SEP "/"
    #define WEB_ROOT "./web"
    #define LIBARY_DIR "./libary"
    #define FFI_EXT ".dylib"
#else
    #define PATH_SEP "/"
    #define WEB_ROOT "./web"
    #define LIBARY_DIR "./libary"
    // ARM 设备（Linux aarch64 / arm）使用 .alib 作为能力库扩展名；
    // Windows / macOS 仍保持各自的原生扩展名。
    #if defined(__aarch64__) || defined(__arm__)
        #define FFI_EXT ".alib"
    #else
        #define FFI_EXT ".so"
    #endif
#endif

