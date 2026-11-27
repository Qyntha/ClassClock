# 考试时钟（Qt 6 版）—— 最小可运行工程
#
# 第一次配置需要告诉 CMake 去哪儿找 Qt：
#   cmake -S . -B build -DCMAKE_PREFIX_PATH=E:/Qt/6.12.0/msvc2022_64
cmake_minimum_required(VERSION 3.21)

# ---------------------------------------------------------------------------
# 版本号：唯一来源是 version.txt（格式 1.0.001）
#   第三位：小改动 +1；到 010 时 tools/bump_version.ps1 会提醒升第二位
#   第二位：积累 10 次小改动后进一（1.0.010 -> 1.1.000）
#   第一位：重大调整时进一（1.1.000 -> 2.0.000）
# ---------------------------------------------------------------------------
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/version.txt" APP_VERSION_RAW)
string(STRIP "${APP_VERSION_RAW}" APP_VERSION)
string(REPLACE "." ";" APP_VERSION_PARTS "${APP_VERSION}")
list(LENGTH APP_VERSION_PARTS APP_VERSION_COUNT)
if(NOT APP_VERSION_COUNT EQUAL 3)
    message(FATAL_ERROR "version.txt 必须是 x.y.zzz 三段式，当前是：${APP_VERSION}")
endif()
list(GET APP_VERSION_PARTS 0 APP_VERSION_MAJOR)
list(GET APP_VERSION_PARTS 1 APP_VERSION_MINOR)
list(GET APP_VERSION_PARTS 2 APP_VERSION_PATCH)
string(REGEX REPLACE "^0+" "" APP_VERSION_PATCH_INT "${APP_VERSION_PATCH}")
if(APP_VERSION_PATCH_INT STREQUAL "")
    set(APP_VERSION_PATCH_INT 0)
endif()

project(exam_clock_qt VERSION ${APP_VERSION_MAJOR}.${APP_VERSION_MINOR}.${APP_VERSION_PATCH_INT}
        DESCRIPTION "教室大屏考试时钟" LANGUAGES CXX RC)

# C++20：theme.h 里用了指定初始化器（.bg = ...），比按位置初始化难出错
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.6 REQUIRED COMPONENTS Widgets Network)

# Qt 6 的标准工程初始化（自动处理 AUTOMOC / AUTOUIC / AUTORCC 等）
qt_standard_project_setup()

# Windows 可执行文件图标：把 .rc 模板展开到构建目录（绝对路径写进 .rc）
configure_file(app.rc.in "${CMAKE_CURRENT_BINARY_DIR}/app.rc" @ONLY)

# 版本号头文件（程序标题、诊断信息都用它）
configure_file(version.h.in "${CMAKE_CURRENT_BINARY_DIR}/version.h" @ONLY)

qt_add_executable(exam_clock_qt
    main.cpp
    mainwindow.cpp
    mainwindow.h
    examdata.cpp
    examdata.h
    ringtone.cpp
    ringtone.h
    exameditor.cpp
    exameditor.h
    ringtonedialog.cpp
    ringtonedialog.h
    historydialog.cpp
    historydialog.h
    scheduler.cpp
    scheduler.h
    timesync.cpp
    timesync.h
    theme.h
    "${CMAKE_CURRENT_BINARY_DIR}/version.h"
    "${CMAKE_CURRENT_BINARY_DIR}/app.rc"
)

target_link_libraries(exam_clock_qt PRIVATE Qt6::Widgets Qt6::Network)

# 让 #include "version.h" 找到构建目录里生成的头文件
target_include_directories(exam_clock_qt PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

# PlaySound 在 winmm 库里（ringtone.cpp 用了 <mmsystem.h>）
if(WIN32)
    target_link_libraries(exam_clock_qt PRIVATE winmm)
endif()

# 窗口 / 任务栏图标：把 256px 的 PNG 编进 exe，运行时用 ":/icons/logo_256.png" 取。
# 注意 qt_standard_project_setup() 只开 AUTOMOC / AUTOUIC，不会自动处理 .qrc，
# 所以这里用 Qt 6 标准的 qt_add_resources（而不是 qt_add_executable 里塞 .qrc）。
qt_add_resources(exam_clock_qt "app_icons"
    PREFIX "/icons"
    BASE "assets"          # 让资源路径就是 :/icons/logo_256.png，不带 assets/ 前缀
    FILES assets/logo_256.png
)

# 开发阶段直接读源码目录下的 exams.json；
# 如果 exe 旁边也有 exams.json，则优先用 exe 旁边那份（部署时用）
target_compile_definitions(exam_clock_qt PRIVATE
    EXAMS_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)

# 教室大屏应用：不要额外的控制台窗口。
# 调试时想看到 qDebug 输出，把它改成 OFF 就会带一个控制台。
set_target_properties(exam_clock_qt PROPERTIES WIN32_EXECUTABLE ON)
