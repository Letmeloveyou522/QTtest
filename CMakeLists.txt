cmake_minimum_required(VERSION 3.16)

project(QtSimpleBank VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 소스에 한글 문자열이 있으므로 MSVC에서는 UTF-8로 읽도록 지정 (MinGW/GCC는 기본이 UTF-8)
if(MSVC)
    add_compile_options(/utf-8)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)
# SQLite용 Qt SQL 모듈은 있으면 사용 (일부 WebAssembly 패키지에는 없을 수 있음)
find_package(Qt6 QUIET COMPONENTS Sql)

qt_standard_project_setup()

# ---------------------------------------------------------------
# 핵심 로직 라이브러리: UI와 분리해서 테스트에서도 그대로 사용
# ---------------------------------------------------------------
qt_add_library(bank_core STATIC
    src/core/Models.h
    src/core/AccountStore.h
    src/core/MemoryAccountStore.h   src/core/MemoryAccountStore.cpp
    src/core/PinHasher.h            src/core/PinHasher.cpp
    src/core/BankService.h          src/core/BankService.cpp
)
target_include_directories(bank_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(bank_core PUBLIC Qt6::Core Qt6::Network)

if(TARGET Qt6::Sql)
    target_sources(bank_core PRIVATE
        src/core/SqliteAccountStore.h src/core/SqliteAccountStore.cpp)
    target_link_libraries(bank_core PUBLIC Qt6::Sql)
    target_compile_definitions(bank_core PUBLIC HAS_QT_SQL)
    message(STATUS "Qt SQL 사용: SQLite 저장소 포함")
else()
    message(STATUS "Qt SQL 없음: 메모리 저장소만 사용")
endif()

# ---------------------------------------------------------------
# 실행 파일
# ---------------------------------------------------------------
qt_add_executable(QtSimpleBank
    src/main.cpp
    src/ui/MainWindow.h    src/ui/MainWindow.cpp
    src/ui/AccountDialog.h src/ui/AccountDialog.cpp
    src/ui/PinDialog.h     src/ui/PinDialog.cpp
)
target_link_libraries(QtSimpleBank PRIVATE bank_core Qt6::Widgets)

# 웹(WebAssembly) 버전은 PC에 설치된 폰트를 쓸 수 없어서 한글 폰트를 앱 안에 넣는다.
# 데스크톱은 OS 폰트(맑은 고딕 등)를 쓰므로 기본으로는 넣지 않는다.
if(EMSCRIPTEN)
    set(_embed_font_default ON)
else()
    set(_embed_font_default OFF)
endif()
option(BANK_EMBED_KOREAN_FONT "한글 폰트(나눔고딕)를 실행 파일에 포함" ${_embed_font_default})
if(BANK_EMBED_KOREAN_FONT)
    qt_add_resources(QtSimpleBank "fonts"
        PREFIX "/"
        FILES resources/fonts/NanumGothic-Regular.ttf
    )
    target_compile_definitions(QtSimpleBank PRIVATE BANK_EMBED_KOREAN_FONT)
endif()

set_target_properties(QtSimpleBank PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
)

# ---------------------------------------------------------------
# 단위 테스트 (WebAssembly 빌드에서는 제외)
# ---------------------------------------------------------------
option(BANK_BUILD_TESTS "단위 테스트 빌드" ON)
if(BANK_BUILD_TESTS AND NOT EMSCRIPTEN)
    enable_testing()
    add_subdirectory(tests)
endif()
