cmake_minimum_required(VERSION 3.24)
project(ms VERSION 0.3.0)
set(CMAKE_CXX_FLAGS_RELEASE "-O3")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR})

add_definitions(-DSTDLIB_TOML_PATH="${CMAKE_SOURCE_DIR}/mono/mono.toml") # Путь к toml файлу
add_definitions(-DSTDLIB_MS_PATH="${CMAKE_SOURCE_DIR}/mono/std") # Модули std.* на MONOSCRIPT
add_definitions(-DFRONTEND_TESTS_PATH="${CMAKE_SOURCE_DIR}/tests/frontend") # Путь к тестам для -run_tests

# Фронтенд не зависит от LLVM, поэтому тесты собираются и без него
add_library(ms_frontend STATIC
    src/lexer/Lexer.cpp
    src/lexer/ParsingFunctions.cpp
    src/parser/Foreign.cpp
    src/parser/Logic.cpp
    src/parser/Parser.cpp
    src/parser/Parsers.cpp
    src/visitors/Register.cpp
    src/visitors/BuiltIn.cpp
    src/visitors/TypeSymbolVisitor/Foreign.cpp
    src/visitors/TypeSymbolVisitor/Expressions.cpp
    src/visitors/TypeSymbolVisitor/Statements.cpp
    src/visitors/TypeSymbolVisitor/Types.cpp
    src/visitors/TypeSymbolVisitor/Utils.cpp
    src/visitors/TypeSymbolVisitor/NotFinished.cpp
    src/visitors/TypeSymbolVisitor/StructClass.cpp
    src/visitors/TypeSymbolVisitor/Operators.cpp
    src/linker/Linker.cpp
    src/linker/Packages.cpp
    src/loader/loader.cpp
    src/loader/project.cpp
    src/CLI/cli.cpp
    src/CLI/ui.cpp
    src/CLI/ast_tools.cpp
    src/CLI/symantic.cpp
    src/visitors/Effects.cpp
    src/CLI/test_runner.cpp
    src/CLI/process.cpp
    src/CLI/plugin.cpp
    src/CLI/project.cpp
    src/errors/ErrorEngine.cpp
)

# Спиннер работает в отдельном потоке
find_package(Threads REQUIRED)
target_link_libraries(ms_frontend PUBLIC Threads::Threads)
target_compile_definitions(ms_frontend PUBLIC MS_VERSION="${PROJECT_VERSION}")

# DEBUG_MODE
if(CMAKE_BUILD_TYPE MATCHES Debug)
  target_compile_definitions(ms_frontend PUBLIC DEBUG=true)
  message(STATUS "Debug mode enabled (DEBUG=true)")
else()
  target_compile_definitions(ms_frontend PUBLIC DEBUG=false)
  message(STATUS "Debug mode disabled (DEBUG=false)")
endif()

find_package(LLVM CONFIG QUIET)


if(LLVM_FOUND)
  message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION}")
  message(STATUS "Using LLVMConfig.cmake in: ${LLVM_DIR}")

  # Врубаем определения LLVM чтобы билдил нормально
  # Строкой через пробел (так отдаёт MSYS2): без разбора CMake склеил бы все -D в одно определение
  separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND ${LLVM_DEFINITIONS})
  add_definitions(${LLVM_DEFINITIONS_LIST})

  # СТАНДАРНАЯ БИБЛИОТЕКА
  # ----------------------
  file(GLOB_RECURSE D_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/mono/*.d") # Все .d файлы в mono и подпапках
  # llhttp 9.5.0, парсер из Node.js: https://github.com/nodejs/llhttp/archive/refs/tags/release/v9.5.0.tar.gz
  # Без llhttp_sse42.c: он только ускоряет и нужен не на всех процессорах
  set(LLHTTP third_party/llhttp)
  # utf8proc 2.12.0, таблицы Unicode 18.0.0: third_party/README.md
  set(UTF8PROC third_party/utf8proc/utf8proc.c)
  add_library(ms_http OBJECT mono/std/net/http.c mono/std/net/httpserver.c
              ${LLHTTP}/api.c ${LLHTTP}/http.c ${LLHTTP}/llhttp.c ${UTF8PROC})
  set_target_properties(ms_http PROPERTIES POSITION_INDEPENDENT_CODE ON)
  set_property(SOURCE ${UTF8PROC} PROPERTY COMPILE_DEFINITIONS UTF8PROC_STATIC)
  if(NOT WIN32)
    # Имена llhttp и utf8proc не должны встретиться с такими же в чужой библиотеке
    set_source_files_properties(${LLHTTP}/api.c ${LLHTTP}/http.c ${LLHTTP}/llhttp.c ${UTF8PROC} PROPERTIES COMPILE_OPTIONS -fvisibility=hidden)
  endif()
  if(WIN32)
    include(cmake/WindowsCurl.cmake)
    # LDC, а не dmd: с -betterC druntime не нужен, и объектник собирается в DLL тем же gcc, что и всё остальное.
    # Триплет msvc, а не windows-gnu: для windows-gnu druntime не объявляет C-рантайм (нет FILE), а UCRT у MSVC
    # и MinGW UCRT64 один и тот же ucrtbase. DLL нужна JIT, статическая libm_std.a нужна ms --compile
    find_program(LDC2 ldc2 REQUIRED)
    set(D_LIB ${CMAKE_BINARY_DIR}/m_std.dll)
    set(D_OBJ ${CMAKE_BINARY_DIR}/m_std.obj)
    set(D_STATIC ${CMAKE_BINARY_DIR}/libm_std.a) # для ms --compile: на Windows программы линкуются статически
    add_custom_command(
        OUTPUT ${D_LIB} ${D_STATIC}
        COMMAND ${LDC2} "-I${CMAKE_SOURCE_DIR}" -betterC -O3 -mtriple=x86_64-pc-windows-msvc -c -singleobj -of=${D_OBJ} ${D_SOURCES}
        # llhttp помечает свои функции dllexport, а тогда линкер перестал бы сам экспортировать все остальные
        COMMAND ${CMAKE_CXX_COMPILER} -shared -Wl,--export-all-symbols -o ${D_LIB} ${D_OBJ} $<TARGET_OBJECTS:ms_http> -lgc ${HTTP_LIBS}
        COMMAND ${CMAKE_COMMAND} -E rm -f ${D_STATIC}
        COMMAND ${CMAKE_AR} rcs ${D_STATIC} ${D_OBJ} $<TARGET_OBJECTS:ms_http>
        DEPENDS ${D_SOURCES} ms_http $<TARGET_OBJECTS:ms_http> ${CURL_ARCHIVE}
        COMMENT "Building D shared library: ${D_LIB}"
        COMMAND_EXPAND_LISTS
    )
  else()
    # Only the headers: http.c loads libcurl.so.4 on the first request
    find_path(CURL_INCLUDE_DIR curl/curl.h REQUIRED)
    target_include_directories(ms_http PRIVATE ${CURL_INCLUDE_DIR})
    set(D_LIB ${CMAKE_BINARY_DIR}/libm_std.so) # Путь к .so библиотеке

    # Создаём .so библиотеку из .d файлов.
    # -O -inline: без них вся библиотека работает как отладочная сборка (strings: 146 -> 81 мс).
    # -release не ставим: он выключает проверки границ внутри самой библиотеки
    add_custom_command(
        OUTPUT ${D_LIB}
        COMMAND dmd "-I${CMAKE_SOURCE_DIR}" -betterC -O -inline -shared -fPIC -L-lgc -of=${D_LIB} ${D_SOURCES}
                $<TARGET_OBJECTS:ms_http> -L-ldl -L-lpthread
        DEPENDS ${D_SOURCES} ms_http $<TARGET_OBJECTS:ms_http>
        COMMENT "Building D shared library: ${D_LIB}"
        COMMAND_EXPAND_LISTS
    )
  endif()
  add_custom_target(build_dlib ALL DEPENDS ${D_LIB}) # Создаём цель для сборки библиотеки
  add_definitions(-DSTDLIB_SO_PATH="${D_LIB}") # Путь к .so библиотеке
  # ----------------------

  # Добавить пути к заголовочным файлам LLVM
  include_directories(${LLVM_INCLUDE_DIRS})

  # Добавить пути к библиотекам LLVM
  link_directories(${LLVM_LIBRARY_DIRS})

  # Ну а тут список компонентов LLVM
  llvm_map_components_to_libnames(llvm_libs
    core
    support
    irreader
    asmparser
    executionengine
    mcjit
    orcjit
    target
    # X86
    # -------
    X86CodeGen
    X86AsmParser
    X86Desc
    X86Info
    # -------
    analysis
    transformutils
    instcombine
    instrumentation
    ipo
    vectorize
    scalaropts
    objcarcopts
    passes
    asmprinter
  )

  add_executable(ms # Create an executable target named ms
      src/main.cpp
      src/CLI/verify.cpp
      src/runtime/codegen/Foreign.cpp
      src/runtime/codegen/Plugins.cpp
      src/runtime/ASTGen.cpp
      src/runtime/CodeGenContext.cpp
      src/runtime/codegen/Declarations.cpp
      src/runtime/codegen/Arrays.cpp
      src/runtime/codegen/Objects.cpp
      src/runtime/codegen/Maps.cpp
      src/runtime/codegen/Statements.cpp
      src/runtime/codegen/Expressions.cpp
      src/runtime/codegen/TypeConversions.cpp
      src/CLI/runner.cpp
      src/CLI/repl.cpp
      src/CLI/lineedit.cpp
      src/CLI/compile.cpp
  )

  option(MS_MONOSAFE "Build optional MONOSAFE contract analysis when Z3 is available" ON)
  if(MS_MONOSAFE)
    add_subdirectory(monosafe)
    if(TARGET monosafe)
      target_link_libraries(ms PRIVATE monosafe)
      set_source_files_properties(src/CLI/verify.cpp PROPERTIES COMPILE_DEFINITIONS MS_MONOSAFE)
    endif()
  endif()

  # Добавляем библиотеку D
  add_dependencies(ms build_dlib)

  # MonoVM: вызов плагинов .wasm. Отдельная библиотека, потому что Wasmtime внутри неё весит 30 МБ.
  # Без Wasmtime ms собирается как раньше, только программы с плагинами не запустит
  set(WASMTIME_DIR "${CMAKE_BINARY_DIR}/wasmtime" CACHE PATH "Wasmtime C API: include/ and lib/")
  if(UNIX AND EXISTS "${WASMTIME_DIR}/include/wasmtime.h" AND EXISTS "${WASMTIME_DIR}/lib/libwasmtime.so")
    add_library(monovm SHARED monovm/bridge.cpp monovm/monovm.cpp)
    target_include_directories(monovm SYSTEM PRIVATE ${WASMTIME_DIR}/include)
    target_link_libraries(monovm PRIVATE -L${WASMTIME_DIR}/lib wasmtime Threads::Threads)
    # Как у самого ms в релизе: чужой libstdc++ может быть старее того, которым собирали
    target_link_options(monovm PRIVATE -static-libstdc++ -static-libgcc)
    # Рядом с libm_std.so, там её ищет loader. Наружу видна одна функция ms_monovm_invoke
    set_target_properties(monovm PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
        CXX_VISIBILITY_PRESET hidden
        BUILD_RPATH "${WASMTIME_DIR}/lib"
        INSTALL_RPATH "$ORIGIN")
    add_dependencies(ms monovm)
    install(TARGETS monovm LIBRARY DESTINATION lib/monoscript)
    install(FILES ${WASMTIME_DIR}/lib/libwasmtime.so DESTINATION lib/monoscript)
    install(FILES ${WASMTIME_DIR}/LICENSE DESTINATION lib/monoscript RENAME Wasmtime-LICENSE OPTIONAL)
    message(STATUS "MonoVM: on, Wasmtime from ${WASMTIME_DIR}")
  else()
    message(STATUS "MonoVM: off, no Wasmtime C API in ${WASMTIME_DIR}. Calling .wasm plugins will not work")
  endif()

  # Сборщик мусора Boehm для объектов в куче: sudo apt install libgc-dev
  find_library(GC_LIBRARY gc REQUIRED)
  find_path(GC_INCLUDE_DIR gc/gc.h REQUIRED)
  target_include_directories(ms PRIVATE ${GC_INCLUDE_DIR})

  target_link_libraries(ms PRIVATE ms_frontend ${llvm_libs} ${GC_LIBRARY})

  if(UNIX AND NOT APPLE)
      target_link_options(ms PRIVATE -Wl,--export-dynamic)
  endif()
  if(WIN32)
      # Программы из JIT работают в основном потоке ms: стек как на Linux (8 МБ), а не 2 МБ по умолчанию у MinGW,
      # иначе глубина рекурсии до паники зависела бы от платформы
      target_link_options(ms PRIVATE -Wl,--stack,8388608)
  endif()

  # УСТАНОВКА
  # ----------------------
  # Раскладка зашита в loader.cpp: ms ищет файлы в <prefix>/lib/monoscript, поэтому не CMAKE_INSTALL_LIBDIR (там бывает lib64)
  # cmake --install build --prefix /usr/local  или  cmake --install build --prefix ~/.local
  set(MS_DATA_DIR lib/monoscript)
  option(MS_BUNDLE_Z3 "Include the Linux Z3 shared library in the installation" OFF)
  if(MS_BUNDLE_Z3)
    if(NOT TARGET monosafe OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
      message(FATAL_ERROR "MS_BUNDLE_Z3 requires a Linux MONOSAFE build")
    endif()
    execute_process(COMMAND "${CMAKE_OBJDUMP}" -p "${Z3_LIBRARY}"
                    OUTPUT_VARIABLE z3_info COMMAND_ERROR_IS_FATAL ANY)
    if(NOT z3_info MATCHES "SONAME[ \t]+(libz3[.a-zA-Z0-9_-]+)")
      message(FATAL_ERROR "Cannot determine Z3 shared library name")
    endif()
    set(z3_soname "${CMAKE_MATCH_1}")
    file(REAL_PATH "${Z3_LIBRARY}" z3_runtime)
    set_property(TARGET ms APPEND PROPERTY INSTALL_RPATH "$ORIGIN/../${MS_DATA_DIR}")
    install(FILES "${z3_runtime}" DESTINATION ${MS_DATA_DIR} RENAME "${z3_soname}")
    # Лицензия лежит в архиве Z3 рядом с bin, а у пакета Debian в /usr/share/doc
    get_filename_component(z3_root "${Z3_LIBRARY}" DIRECTORY)
    find_file(Z3_LICENSE NAMES LICENSE.txt copyright PATHS "${z3_root}/.." /usr/share/doc/libz3-4 NO_DEFAULT_PATH REQUIRED)
    install(FILES "${Z3_LICENSE}" DESTINATION ${MS_DATA_DIR} RENAME Z3-LICENSE)
  endif()
  install(TARGETS ms RUNTIME DESTINATION bin)
  install(FILES ${D_LIB} mono/mono.toml DESTINATION ${MS_DATA_DIR})
  install(FILES third_party/llhttp/LICENSE DESTINATION ${MS_DATA_DIR} RENAME llhttp-LICENSE)
  install(FILES third_party/utf8proc/LICENSE.md DESTINATION ${MS_DATA_DIR} RENAME utf8proc-LICENSE)
  if(WIN32)
      # libgc.a рядом с libm_std.a: ms --compile линкует программы статически, и от MSYS2 нужен только gcc.
      # DLL, без которых не стартует ms.exe (libgc-1, libstdc++ и др.), докладывает в bin релизный workflow
      find_library(GC_STATIC_LIBRARY NAMES libgc.a REQUIRED)
      install(FILES ${D_STATIC} ${GC_STATIC_LIBRARY} ${CURL_ARCHIVE} DESTINATION ${MS_DATA_DIR})
  endif()
  install(DIRECTORY mono/std/ DESTINATION ${MS_DATA_DIR}/std
      FILES_MATCHING PATTERN "*.ms"
      PATTERN "_test" EXCLUDE
      PATTERN ".ms-check-*" EXCLUDE) # временные копии плагина VS Code
  # ----------------------
else()
  message(WARNING "LLVM не найден: ms не будет собран, доступны только тесты фронтенда")
endif()

# ТЕСТЫ
# ----------------------
enable_testing()
if(TARGET monosafe)
  add_test(NAME monosafe-contracts COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/monosafe/check.py $<TARGET_FILE:ms>)
  add_test(NAME monosafe-probes COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/monosafe/probes.py $<TARGET_FILE:ms>)
endif()

add_executable(ms_check tests/ms_check.cpp)
target_link_libraries(ms_check PRIVATE ms_frontend)

add_executable(run_tests tests/run_tests.cpp)
target_link_libraries(run_tests PRIVATE ms_frontend)

set_target_properties(ms_check run_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests)

if(LLVM_FOUND)
  add_test(NAME frontend COMMAND ms --run_tests)
else()
  add_test(NAME frontend COMMAND run_tests $<TARGET_FILE:ms_check> ${CMAKE_SOURCE_DIR}/tests/frontend)
endif()

if(UNIX)
  add_executable(test_runner_checks tests/test_runner_checks.cpp)
  target_link_libraries(test_runner_checks PRIVATE ms_frontend)
  set_target_properties(test_runner_checks PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests)
  add_test(NAME test-runner COMMAND test_runner_checks)
endif()

add_test(NAME std-docs COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/std_docs.py)

# Все сочетания типа, источника значения и контекста: около минуты на режим, поэтому отдельно от обычных тестов
if(LLVM_FOUND)
  add_test(NAME effects-cli COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/effects_cli.py $<TARGET_FILE:ms>)
  add_test(NAME os-env COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/os_env.py $<TARGET_FILE:ms>)
  add_test(NAME http-client COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/http_client.py $<TARGET_FILE:ms>)
  add_test(NAME http-features COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/http_features.py $<TARGET_FILE:ms>)
  add_test(NAME http-server COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/http_server.py $<TARGET_FILE:ms>)
  add_test(NAME text-data COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/text_data.py $<TARGET_FILE:ms>)
  add_test(NAME log-stderr COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/log_stderr.py $<TARGET_FILE:ms>)
  add_test(NAME projects COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/projects.py $<TARGET_FILE:ms>)
  add_test(NAME cli-paths COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/cli_paths.py $<TARGET_FILE:ms>)
  if(UNIX)
    add_test(NAME http-unix COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/http_unix.py $<TARGET_FILE:ms>)
    add_test(NAME monodocker COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/monodocker.py $<TARGET_FILE:ms>)
    add_test(NAME fs-write COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/fs_write.py $<TARGET_FILE:ms>)
  endif()
  if(TARGET monovm)
    add_test(NAME plugins COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/plugins.py $<TARGET_FILE:ms>)
    set_tests_properties(plugins PROPERTIES SKIP_RETURN_CODE 77) # нет zig
  endif()
  add_custom_target(test-matrix
      COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/matrix.py $<TARGET_FILE:ms>
      COMMAND python3 -I ${CMAKE_SOURCE_DIR}/tests/casts.py $<TARGET_FILE:ms>
      DEPENDS ms
      USES_TERMINAL
  )
endif()

# Собирает только нужное для тестов и сразу гоняет их
add_custom_target(test-frontend
    COMMAND run_tests $<TARGET_FILE:ms_check> ${CMAKE_SOURCE_DIR}/tests/frontend
    DEPENDS ms_check run_tests
    USES_TERMINAL
)
# ----------------------

# Билд с дебагом : cmake -B build -DCMAKE_BUILD_TYPE=Debug && cmake --build build
# Билд без дебага : cmake -B build -DCMAKE_BUILD_TYPE=Release
# Тесты фронтенда : ./ms -run_tests или без LLVM: cmake --build build --target test-frontend
# Перебор сочетаний : cmake --build build --target test-matrix
