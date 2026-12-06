cmake_minimum_required(VERSION 3.21)

project(FluentOffice VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
# 生成 compile_commands.json：供 IDE（VS Code C/C++ / clangd）正确解析 Qt 头文件，
# 避免误报 "card_widget.cpp 21 个错误" 之类的假错误
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Svg PrintSupport)

set(SOURCES
    src/main.cpp
    src/app/theme.cpp
    src/app/recent_files.cpp
    src/components/fluent_icon.cpp
    src/components/fluent_dialog.cpp
    src/components/fluent_menu.cpp
    src/components/find_widget.cpp
    src/components/code_editor.cpp
    src/components/buttons.cpp
    src/components/tab_bar.cpp
    src/components/search_line_edit.cpp
    src/components/card_widget.cpp
    src/components/scroll_area.cpp
    src/components/frameless_window.cpp
    src/components/title_bar.cpp
    src/components/settings_dialog.cpp
    src/pages/home_page.cpp
    src/pages/document_page.cpp
    src/pages/text_editor_page.cpp
    src/pages/markdown_page.cpp
    src/pages/pdf_page.cpp
    src/pages/pdfcore.cpp
    src/main_window.cpp
)

set(HEADERS
    src/app/theme.h
    src/app/recent_files.h
    src/components/fluent_icon.h
    src/components/fluent_dialog.h
    src/components/fluent_menu.h
    src/components/find_widget.h
    src/components/code_editor.h
    src/components/buttons.h
    src/components/tab_bar.h
    src/components/search_line_edit.h
    src/components/card_widget.h
    src/components/scroll_area.h
    src/components/frameless_window.h
    src/components/title_bar.h
    src/components/settings_dialog.h
    src/pages/home_page.h
    src/pages/document_page.h
    src/pages/text_editor_page.h
    src/pages/markdown_page.h
    src/pages/pdf_page.h
    src/pages/pdfcore.h
    src/main_window.h
)

qt_add_executable(FluentOffice WIN32
    ${SOURCES}
    ${HEADERS}
    assets.qrc
)

target_include_directories(FluentOffice PRIVATE src)

# ---- MuPDF（纯 C++ 进程内 PDF 引擎，参考 SweetPDF）----
# 3rdparty/mupdf/ 内含官方头文件（include/）、导入库（mupdfcpp64.lib）与运行时 DLL。
set(MUPDF_DIR ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/mupdf)
target_include_directories(FluentOffice PRIVATE ${MUPDF_DIR}/include)
target_link_libraries(FluentOffice PRIVATE ${MUPDF_DIR}/mupdfcpp64.lib)
# 运行时把 DLL 拷到 exe 旁
add_custom_command(TARGET FluentOffice POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${MUPDF_DIR}/mupdfcpp64.dll $<TARGET_FILE_DIR:FluentOffice>
    COMMENT "Copy mupdfcpp64.dll")

target_link_libraries(FluentOffice PRIVATE
    Qt6::Widgets
    Qt6::Svg
    Qt6::PrintSupport
)

if(WIN32)
    target_link_libraries(FluentOffice PRIVATE dwmapi user32)
endif()

# Windows: MinGW 下 release 直接跑; windeployqt 由 build_and_run.bat 完成
set_target_properties(FluentOffice PROPERTIES
    MACOSX_BUNDLE FALSE
)
