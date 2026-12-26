# Keep the installed --compile toolchain self-contained. The MSYS2 curl package
# also needs third-party TLS, compression and protocol libraries.
include(ExternalProject)
set(curl_root "${CMAKE_BINARY_DIR}/http-curl")
set(CURL_ARCHIVE "${CMAKE_BINARY_DIR}/libcurl.a")
ExternalProject_Add(http_curl
    URL https://curl.se/download/curl-8.24.0.tar.xz
    URL_HASH SHA256=fc2186817a3966cc99567da5d7284bcd5ed0538d654a634f666ebeeeebe4b174
    TLS_VERIFY ON
    CMAKE_ARGS -DCMAKE_INSTALL_PREFIX=${curl_root} -DCMAKE_INSTALL_LIBDIR=lib
        -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DBUILD_STATIC_LIBS=ON
        -DBUILD_CURL_EXE=OFF -DBUILD_TESTING=OFF -DBUILD_LIBCURL_DOCS=OFF -DBUILD_MISC_DOCS=OFF
        -DCURL_USE_SCHANNEL=ON -DCURL_USE_OPENSSL=OFF -DENABLE_THREADED_RESOLVER=ON
        -DCURL_ZLIB=OFF -DCURL_BROTLI=OFF -DCURL_ZSTD=OFF -DUSE_NGHTTP2=OFF
        -DCURL_USE_LIBPSL=OFF -DUSE_LIBIDN2=OFF -DCURL_USE_LIBSSH2=OFF -DCURL_DISABLE_LDAP=ON
    BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --target install
          COMMAND ${CMAKE_COMMAND} -E copy ${curl_root}/lib/libcurl.a ${CURL_ARCHIVE}
    BUILD_BYPRODUCTS ${CURL_ARCHIVE}
    INSTALL_COMMAND "")
add_dependencies(ms_http http_curl)
target_include_directories(ms_http BEFORE PRIVATE ${curl_root}/include)
target_compile_definitions(ms_http PRIVATE CURL_STATICLIB)
set(HTTP_LIBS ${CURL_ARCHIVE} -lws2_32 -liphlpapi -lbcrypt -lcrypt32 -lsecur32)
ExternalProject_Get_Property(http_curl SOURCE_DIR)
install(FILES "${SOURCE_DIR}/COPYING" DESTINATION lib/monoscript RENAME curl-LICENSE)
