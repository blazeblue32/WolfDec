# Linux build of WolfDec. Windows keeps using src/WolfDec.sln.
cmake_minimum_required(VERSION 3.21)
project(WolfDec VERSION 0.3.3 LANGUAGES CXX)

if(WIN32)
	message(FATAL_ERROR "Use src/WolfDec.sln to build on Windows.")
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

# The decryption code (a slightly modified DxLib) with the Linux compatibility layer.
set(THIRD_PARTY src/WolfDec/3rdParty)
add_library(dxarchive STATIC
	${THIRD_PARTY}/DXArchive.cpp
	${THIRD_PARTY}/DXArchiveVer5.cpp
	${THIRD_PARTY}/DXArchiveVer6.cpp
	${THIRD_PARTY}/Huffman.cpp
	src/linux/compat/charcode.cpp
	src/linux/compat/port.cpp
)
target_include_directories(dxarchive PUBLIC src/linux/compat ${THIRD_PARTY})
target_compile_definitions(dxarchive PUBLIC "__int64=long long" _FILE_OFFSET_BITS=64)
# Written for MSVC: warnings are silenced, and the old code needs aliasing and
# permissive conversions left alone.
target_compile_options(dxarchive PRIVATE -w -fpermissive -fno-strict-aliasing)

qt_add_executable(wolfdec
	src/linux/main.cpp
	src/linux/core/extractor.cpp
	src/linux/gui/ArchiveDelegate.cpp
	src/linux/gui/BatchRunner.cpp
	src/linux/gui/MainWindow.cpp
	src/linux/gui/Theme.cpp
)
qt_add_resources(wolfdec resources
	PREFIX /
	BASE src/linux/resources
	FILES
		src/linux/resources/wolfdec.svg
		src/linux/resources/drop.svg
		src/linux/resources/arrow.svg
)
target_compile_definitions(wolfdec PRIVATE WOLFDEC_VERSION="${PROJECT_VERSION}")
target_compile_options(wolfdec PRIVATE -Wall -Wextra)
target_link_libraries(wolfdec PRIVATE dxarchive Qt6::Widgets)

# Installation: program, application menu entry, icon and .wolf file association.
configure_file(src/linux/resources/wolfdec.desktop.in wolfdec.desktop @ONLY)
install(TARGETS wolfdec RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/wolfdec.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES src/linux/resources/wolfdec.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES src/linux/resources/wolfdec-mime.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages)
