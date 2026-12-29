# CMakeList.txt: gapaNEXT 的 CMake 项目，在此处包括源代码并定义
# 项目特定的逻辑。
#
cmake_minimum_required(VERSION 3.10)
project("gapaNEXT" VERSION 1.2.0)

# 如果支持，请为 MSVC 编译器启用热重载。
if(POLICY CMP0141)
	cmake_policy(SET CMP0141 NEW)
	set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT
		"$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>"
	)
endif()
add_compile_options(/wd4244)
add_compile_options(/wd4267)
add_compile_options(/utf-8)
add_compile_options(/EHsc)

option(GAPA_REPL "Enable repl cli" OFF)
option(GAPA_PWA "Build webui in PWA mode (manifest, service worker, icons)" OFF)

add_subdirectory("asio")

set(CROW_INSTALL OFF)
add_subdirectory("Crow")
set(srcs
	"src/main.cpp"
	"src/repl.cpp"
	"src/repl.h"
	"src/websvr.h"
	"src/websvr.cpp"
	"src/gamma.cpp"
	"src/gamma.h"
	"src/foreground.cpp"
	"src/foreground.h"
	"src/tray.h"
	"src/tray.cpp"
	"src/resources.rc"
)

if(${GAPA_REPL})
	add_executable(gapaNEXT
		${srcs}
	)
	add_compile_definitions(GAPA_REPL)
else()
	add_executable(gapaNEXT WIN32
		${srcs}
	)
	target_link_options(gapaNEXT PRIVATE "/ENTRY:mainCRTStartup")
endif()

target_compile_definitions(gapaNEXT PRIVATE
	"GAPA_VERSION=\"${PROJECT_VERSION}\""
	"GAPA_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}"
	"GAPA_VERSION_MINOR=${PROJECT_VERSION_MINOR}"
	"GAPA_VERSION_PATCH=${PROJECT_VERSION_PATCH}"
)

# webui 构建：默认不带 PWA（manifest / service worker / 图标），
# GAPA_PWA=ON 时生成 PWA 图标并把 static-pwa 一并拷贝到 dist。
# 注意：cmake -E env 启动子进程时不解析 .cmd 扩展名，Windows 上必须用 npm.cmd。
if(WIN32)
	set(WEBUI_NPM "npm.cmd")
else()
	set(WEBUI_NPM "npm")
endif()

if(GAPA_PWA)
	set(WEBUI_PWA_ENV "GAPA_PWA=ON")
	set(WEBUI_PWA_COPY
		COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/webui/static-pwa
			${CMAKE_SOURCE_DIR}/dist
	)
else()
	set(WEBUI_PWA_ENV "GAPA_PWA=OFF")
endif()

add_custom_target(webui ALL
	COMMAND ${WEBUI_NPM} install
	COMMAND ${CMAKE_COMMAND} -E env ${WEBUI_PWA_ENV} ${WEBUI_NPM} run build
	WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/webui
	COMMAND ${CMAKE_COMMAND} -E rm -rf ${CMAKE_SOURCE_DIR}/dist
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/webui/build
		${CMAKE_SOURCE_DIR}/dist
	${WEBUI_PWA_COPY}
)

# GDI32: SetDeviceGammaRamp / GetDeviceGammaRamp
target_link_libraries(gapaNEXT gdi32.lib Crow)

# DPI Per-Monitor V2: merge manifest after link (avoids linker flag conflicts)
find_program(MT_EXE mt.exe)
if(MT_EXE)
    add_custom_command(TARGET gapaNEXT POST_BUILD
        COMMAND "${MT_EXE}" -nologo
            -manifest "${CMAKE_SOURCE_DIR}/src/app.manifest"
            "-updateresource:$<TARGET_FILE:gapaNEXT>$<SEMICOLON>#1"
        COMMENT "Merging DPI manifest..."
    )
endif()

# 请求提权（highestAvailable: 有管理员权限时自动提升）
# target_link_options(gapaNEXT
# 	PRIVATE "/MANIFESTUAC:level='highestAvailable' uiAccess='false'"
# )

if(CMAKE_VERSION VERSION_GREATER 3.12)
	set_property(TARGET gapaNEXT PROPERTY CXX_STANDARD 20)
endif()

install(
	TARGETS gapaNEXT
	RUNTIME DESTINATION ${CMAKE_INSTALL_PREFIX}
)
install(
	DIRECTORY ${CMAKE_SOURCE_DIR}/dist
	DESTINATION ${CMAKE_INSTALL_PREFIX}
)
