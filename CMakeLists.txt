#/****************************************************************************
# Copyright (c) 2013-2014 cocos2d-x.org
# Copyright (c) 2015-2017 Chukong Technologies Inc.
#
# http://www.cocos2d-x.org
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:

# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.

# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
# THE SOFTWARE.
# ****************************************************************************/

cmake_minimum_required(VERSION 3.16)

set(APP_NAME CardGame)

project(${APP_NAME})

# Pure logic can be built and tested without the Cocos SDK or rendering libraries.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(FOGHARBOR_BUILD_GAME "Build the Cocos2d-x graphical game" ON)
include(CTest)
add_library(fog_logic STATIC
    Classes/Cards/Card.cpp Classes/Cards/CardFactory.cpp
    Classes/Cards/Character.cpp Classes/Cards/Relic.cpp Classes/Cards/RelicManager.cpp
    Classes/Adventure/Enemy.cpp Classes/Adventure/EnemyFactory.cpp
    Classes/Adventure/MapManager.cpp Classes/Adventure/RewardManager.cpp
    Classes/Adventure/AdventureManager.cpp
    Classes/Battle/DeckPile.cpp Classes/Battle/EffectResolver.cpp
    Classes/Battle/TurnManager.cpp Classes/Battle/BattleLog.cpp Classes/Battle/BattleManager.cpp)
target_include_directories(fog_logic PUBLIC Classes)
target_compile_features(fog_logic PUBLIC cxx_std_17)
add_library(fog_network STATIC
    Classes/Network/NetworkMessage.cpp Classes/Network/NetworkManager.cpp
    Classes/Network/RoomManager.cpp Classes/Network/NetworkBattleSync.cpp
    Classes/Network/LanDiscovery.cpp)
target_link_libraries(fog_network PUBLIC fog_logic)
if(WIN32)
    target_link_libraries(fog_network PUBLIC ws2_32)
endif()
if(MSVC)
    target_compile_options(fog_logic PUBLIC /utf-8)
    target_compile_options(fog_network PRIVATE /W4)
endif()
if(BUILD_TESTING)
    foreach(test BattleTest CardTest AdventureTest NetworkTest)
        add_executable(${test} Tests/${test}.cpp)
        target_link_libraries(${test} PRIVATE fog_network)
        # Existing tests use assert for calls as well as checks. Keep them active in Release.
        if(MSVC)
            target_compile_options(${test} PRIVATE /UNDEBUG)
        else()
            target_compile_options(${test} PRIVATE -UNDEBUG)
        endif()
        add_test(NAME ${test} COMMAND ${test})
    endforeach()
    set_tests_properties(NetworkTest PROPERTIES TIMEOUT 60 RUN_SERIAL TRUE)
endif()
if(NOT FOGHARBOR_BUILD_GAME)
    return()
endif()


if(XCODE)
    if(NOT DEFINED CMAKE_XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET)
        SET (CMAKE_XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET 8.0)
    endif()
endif()

if(NOT DEFINED BUILD_ENGINE_DONE) # to test CardGame into root project
    set(COCOS2DX_ROOT_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cocos2d)
    set(CMAKE_MODULE_PATH ${COCOS2DX_ROOT_PATH}/cmake/Modules/)

    include(CocosBuildSet)
    add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos ${ENGINE_BINARY_PATH}/cocos/core)
endif()

# record sources, headers, resources...
set(GAME_SOURCE)
set(GAME_HEADER)

set(GAME_RES_FOLDER
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources"
    )
if(APPLE OR WINDOWS)
    cocos_mark_multi_resources(common_res_files RES_TO "Resources" FOLDERS ${GAME_RES_FOLDER})
endif()

# add cross-platforms source files and header files 
list(APPEND GAME_SOURCE
     Classes/AppDelegate.cpp
     Classes/HelloWorldScene.cpp
     Classes/GameSession.cpp
     Classes/MainMenuScene.cpp
     Classes/Network/LobbyScene.cpp
     Classes/Network/RoomScene.cpp
     )
list(APPEND GAME_HEADER
     Classes/AppDelegate.h
     Classes/HelloWorldScene.h
     )

if(ANDROID)
    # change APP_NAME to the share library name for Android, it's value depend on AndroidManifest.xml
    set(APP_NAME MyGame)
    list(APPEND GAME_SOURCE
         proj.android/app/jni/hellocpp/main.cpp
         )
elseif(LINUX)
    list(APPEND GAME_SOURCE
         proj.linux/main.cpp
         )
elseif(WINDOWS)
    list(APPEND GAME_HEADER
         proj.win32/main.h
         proj.win32/resource.h
         )
    list(APPEND GAME_SOURCE
         proj.win32/main.cpp
         proj.win32/game.rc
         ${common_res_files}
         )
elseif(APPLE)
    if(IOS)
        list(APPEND GAME_HEADER
             proj.ios_mac/ios/AppController.h
             proj.ios_mac/ios/RootViewController.h
             )
        set(APP_UI_RES
            proj.ios_mac/ios/LaunchScreen.storyboard
            proj.ios_mac/ios/LaunchScreenBackground.png
            proj.ios_mac/ios/Images.xcassets
            )
        list(APPEND GAME_SOURCE
             proj.ios_mac/ios/main.m
             proj.ios_mac/ios/AppController.mm
             proj.ios_mac/ios/RootViewController.mm
             proj.ios_mac/ios/Prefix.pch
             ${APP_UI_RES}
             )
    elseif(MACOSX)
        set(APP_UI_RES
            proj.ios_mac/mac/Icon.icns
            proj.ios_mac/mac/Info.plist
            )
        list(APPEND GAME_SOURCE
             proj.ios_mac/mac/main.cpp
             proj.ios_mac/mac/Prefix.pch
             ${APP_UI_RES}
             )
    endif()
    list(APPEND GAME_SOURCE ${common_res_files})
endif()

# mark app complie info and libs info
set(all_code_files
    ${GAME_HEADER}
    ${GAME_SOURCE}
    )
if(NOT ANDROID)
    add_executable(${APP_NAME} ${all_code_files})
else()
    add_library(${APP_NAME} SHARED ${all_code_files})
    add_subdirectory(${COCOS2DX_ROOT_PATH}/cocos/platform/android ${ENGINE_BINARY_PATH}/cocos/platform)
    target_link_libraries(${APP_NAME} -Wl,--whole-archive cpp_android_spec -Wl,--no-whole-archive)
endif()

# Register UI implementations separately; no Cocos dependency reaches the logic tests.
file(GLOB_RECURSE FOG_UI_SOURCES CONFIGURE_DEPENDS
    Classes/Battle/*Scene.cpp Classes/Battle/*Layer.cpp Classes/Battle/*Panel.cpp
    Classes/Cards/*Scene.cpp Classes/Cards/*Layer.cpp Classes/Cards/*View.cpp
    Classes/Adventure/*Scene.cpp Classes/Adventure/*View.cpp Classes/UI/*.cpp)
target_sources(${APP_NAME} PRIVATE ${FOG_UI_SOURCES})
target_compile_features(${APP_NAME} PRIVATE cxx_std_17)
target_link_libraries(${APP_NAME} cocos2d fog_network)
target_include_directories(${APP_NAME}
        PRIVATE Classes
        PRIVATE ${COCOS2DX_ROOT_PATH}/cocos/audio/include/
)

# mark app resources
setup_cocos_app_config(${APP_NAME})
if(APPLE)
    set_target_properties(${APP_NAME} PROPERTIES RESOURCE "${APP_UI_RES}")

    if(MACOSX)
        set_xcode_property(${APP_NAME} INFOPLIST_FILE "${CMAKE_CURRENT_SOURCE_DIR}/proj.ios_mac/mac/Info.plist")
    elseif(IOS)
        set_xcode_property(${APP_NAME} INFOPLIST_FILE "${CMAKE_CURRENT_SOURCE_DIR}/proj.ios_mac/ios/Info.plist")
        set_xcode_property(${APP_NAME} ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon")
    endif()

    # For code-signing, set the DEVELOPMENT_TEAM:
    #set_xcode_property(${APP_NAME} DEVELOPMENT_TEAM "GRLXXXX2K9")
elseif(WINDOWS)
    cocos_copy_target_dll(${APP_NAME})
endif()

if(LINUX OR WINDOWS)
    cocos_get_resource_path(APP_RES_DIR ${APP_NAME})
    add_custom_command(TARGET ${APP_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/Resources" "$<TARGET_FILE_DIR:${APP_NAME}>/Resources")
endif()
