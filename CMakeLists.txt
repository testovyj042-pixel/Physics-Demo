cmake_minimum_required(VERSION 3.22.1)
project(PhysicsDemo C CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)   # без оптимизации физика в 10 раз медленнее
endif()
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -O3)

# Физический движок (C++ с C-интерфейсом)
add_library(phys STATIC
    engine/src/world.cpp
    engine/src/collide.cpp
    engine/src/phys_c.cpp)
target_include_directories(phys PUBLIC engine/include)

# Папка TEST: 50 демонстраций + загрузчик своих тестов
add_library(scenes STATIC
    TEST/scenes.c
    TEST/scenes_extra.c
    TEST/custom.c
    TEST/scene01_smash.c
    TEST/scene02_domino.c
    TEST/scene03_wrecking.c
    TEST/scene04_explosion.c
    TEST/scene05_cradle.c
    TEST/scene06_bridge.c
    TEST/scene07_jelly.c
    TEST/scene08_galton.c
    TEST/scene09_tornado.c
    TEST/scene10_blackhole.c)
target_include_directories(scenes PUBLIC TEST)
target_link_libraries(scenes PUBLIC phys m)

if(ANDROID)
    set(GLUE ${ANDROID_NDK}/sources/android/native_app_glue)
    add_library(physicsdemo SHARED
        app/src/main/cpp/main_android.c
        renderer/app.c
        renderer/renderer.c
        ${GLUE}/android_native_app_glue.c)
    target_include_directories(physicsdemo PRIVATE renderer ${GLUE})
    target_link_libraries(physicsdemo scenes phys android log EGL GLESv3 m)
    # не выбрасывать точку входа NativeActivity + поддержка страниц 16 КБ (Android 15+)
    target_link_options(physicsdemo PRIVATE
        "-u" "ANativeActivity_onCreate" "-Wl,-z,max-page-size=16384")
else()
    # на компьютере собираются только автотесты физики
    add_executable(test_physics TEST/test_physics.c)
    target_link_libraries(test_physics scenes phys m)
    enable_testing()
    add_test(NAME physics COMMAND test_physics)
endif()
