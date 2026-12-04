# Este arquivo CMakeLists.txt foi adaptado a partir do projeto castor
# do PET INF/UFRGS (https://github.com/petcomputacaoufrgs/castor-fcg),
# com algumas modificações vindas do arquivo CMakeLists.txt criado
# pelos alunos Luis Melo e Santiago Gonzaga em 2023/1.

# Arquivos fonte C/C++. Inclua nesta lista todos os arquivos que devem
# ser compilados.
set(SOURCES
  src/main.cpp
  src/course/correcao.cpp
  src/ui/textrendering.cpp
  src/ui/FlightHud.cpp
  src/ui/HudLayout.cpp
  src/ui/HudNeedleMotion.cpp
  src/ui/HudInspection.cpp
  src/aircraft/FlightTelemetry.cpp
  src/aircraft/AircraftCatalog.cpp
  src/aircraft/PilotCrew.cpp
  src/aircraft/Propeller.cpp
  src/aircraft/AircraftLights.cpp
  src/render/AircraftLightRenderer.cpp
  src/render/AircraftLightsInspection.cpp
  src/ui/FrontendModel.cpp
  src/ui/FrontendScreen.cpp
  src/ui/FrontendInspection.cpp
  src/collision/collisions.cpp
  src/collision/CollisionWorld.cpp
  src/collision/AircraftContacts.cpp
  src/collision/CollisionDebug.cpp
  src/mission/Airports.cpp
  src/mission/FlightMission.cpp
  src/mission/MissionInspection.cpp
  src/ui/MissionOverlay.cpp
  src/ui/MissionMarker.cpp
  src/third_party/tiny_obj_loader.cpp
  src/third_party/stb_image.cpp
  src/third_party/glad.c
  src/aircraft/Aircraft.cpp
  src/aircraft/FlightModel.cpp
  src/aircraft/FlightControls.cpp
  src/aircraft/FlightProfile.cpp
  src/animation/BezierPath.cpp
  src/aircraft/BezierFlight.cpp
  src/render/ModelRenderer.cpp
  src/render/WindSway.cpp
  src/render/TreeField.cpp
  src/render/TreeRenderer.cpp
  src/render/MapClip.cpp
  src/render/GameScene.cpp
  src/camera/CameraController.cpp
  src/camera/CameraInput.cpp
  src/platform/FrameLimiter.cpp
  src/render/MaterialPolicy.cpp
  src/camera/MouseCapture.cpp
  src/render/RenderInspection.cpp
)

cmake_minimum_required(VERSION 3.5.0)

project(LAB_FCG VERSION 1.0.0)

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

set(CMAKE_CXX_STANDARD          11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS        OFF)

if(WIN32)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG   "${PROJECT_SOURCE_DIR}/bin/Debug")
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE "${PROJECT_SOURCE_DIR}/bin/Release")
elseif(UNIX)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/bin/Linux")
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()
message(STATUS
  "Build type: ${CMAKE_BUILD_TYPE}

               Change the build type on the command line with

                   -DCMAKE_BUILD_TYPE=type

               for type in {Release, Debug, RelWithDebInfo}.
")

set(EXECUTABLE_NAME main)

# Verifica se todos os arquivos fonte estão presentes no diretório
# atual. Se não estão, avisa sobre CMakeLists mal configurado.
foreach(source_file IN LISTS SOURCES)
  if(NOT EXISTS ${PROJECT_SOURCE_DIR}/${source_file})
    message(FATAL_ERROR "
O arquivo ${PROJECT_SOURCE_DIR}/${source_file} não existe.
Por favor, atualize a lista de arquivos fonte no arquivo CMakeLists.txt.")
    break()
  endif()
endforeach()

add_executable(${EXECUTABLE_NAME} ${SOURCES})
target_link_libraries(${EXECUTABLE_NAME} Threads::Threads)

target_include_directories(${EXECUTABLE_NAME} BEFORE PRIVATE ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/src)

# AI-assisted CPU regression checks: no window, graphics driver or assets needed.
include(CTest)
if(BUILD_TESTING)
  add_executable(aircraft_lights_test tests/AircraftLightsTest.cpp src/aircraft/AircraftLights.cpp)
  target_include_directories(aircraft_lights_test PRIVATE include src)
  add_test(NAME aircraft_lights COMMAND aircraft_lights_test)
  add_executable(responsive_loading_test tests/ResponsiveLoadingTest.cpp)
  target_include_directories(responsive_loading_test PRIVATE src)
  target_link_libraries(responsive_loading_test Threads::Threads)
  add_test(NAME responsive_loading COMMAND responsive_loading_test)
  add_executable(frontend_model_test tests/FrontendModelTest.cpp src/ui/FrontendModel.cpp)
  target_include_directories(frontend_model_test PRIVATE src)
  add_test(NAME frontend_model COMMAND frontend_model_test)
  add_executable(airports_test tests/AirportsTest.cpp src/mission/Airports.cpp)
  target_include_directories(airports_test PRIVATE include src)
  add_test(NAME airports COMMAND airports_test)
  add_executable(flight_mission_test tests/FlightMissionTest.cpp src/mission/FlightMission.cpp src/mission/Airports.cpp)
  target_include_directories(flight_mission_test PRIVATE include src)
  add_test(NAME flight_mission COMMAND flight_mission_test)
  add_executable(collisions_test tests/CollisionsTest.cpp src/collision/collisions.cpp)
  target_include_directories(collisions_test PRIVATE include src)
  add_test(NAME collisions COMMAND collisions_test)
  add_executable(collision_world_test tests/CollisionWorldTest.cpp src/collision/CollisionWorld.cpp src/collision/collisions.cpp)
  target_include_directories(collision_world_test PRIVATE include src)
  add_test(NAME collision_world COMMAND collision_world_test)
  add_executable(aircraft_contacts_test tests/AircraftContactsTest.cpp src/collision/AircraftContacts.cpp src/collision/CollisionWorld.cpp src/collision/collisions.cpp)
  target_include_directories(aircraft_contacts_test PRIVATE include src)
  add_test(NAME aircraft_contacts COMMAND aircraft_contacts_test)
  add_executable(hud_needle_motion_test tests/HudNeedleMotionTest.cpp src/ui/HudNeedleMotion.cpp)
  target_include_directories(hud_needle_motion_test PRIVATE include src)
  add_test(NAME hud_needle_motion COMMAND hud_needle_motion_test)
  add_executable(flight_telemetry_test tests/FlightTelemetryTest.cpp src/aircraft/FlightTelemetry.cpp)
  target_include_directories(flight_telemetry_test PRIVATE include src)
  add_test(NAME flight_telemetry COMMAND flight_telemetry_test)
  add_executable(flight_controls_test tests/FlightControlsTest.cpp src/aircraft/FlightControls.cpp src/aircraft/Aircraft.cpp src/aircraft/FlightProfile.cpp)
  target_include_directories(flight_controls_test PRIVATE include src)
  add_test(NAME flight_controls COMMAND flight_controls_test)
  add_executable(flight_model_test tests/FlightModelTest.cpp src/aircraft/FlightModel.cpp src/aircraft/FlightControls.cpp src/aircraft/Aircraft.cpp src/aircraft/FlightProfile.cpp)
  target_include_directories(flight_model_test PRIVATE include src)
  add_test(NAME flight_model COMMAND flight_model_test)
  add_executable(hud_layout_test tests/HudLayoutTest.cpp src/ui/HudLayout.cpp)
  target_include_directories(hud_layout_test PRIVATE src)
  add_test(NAME hud_layout COMMAND hud_layout_test)
  add_executable(bezier_flight_test tests/BezierFlightTest.cpp src/animation/BezierPath.cpp src/aircraft/BezierFlight.cpp)
  target_include_directories(bezier_flight_test PRIVATE include src)
  add_test(NAME bezier_flight COMMAND bezier_flight_test)
  add_executable(camera_controller_test tests/CameraControllerTest.cpp src/camera/CameraController.cpp)
  target_include_directories(camera_controller_test PRIVATE include src)
  add_test(NAME camera_controller COMMAND camera_controller_test)
  add_executable(camera_input_test tests/CameraInputTest.cpp src/camera/CameraInput.cpp src/camera/CameraController.cpp)
  target_include_directories(camera_input_test PRIVATE include src)
  add_test(NAME camera_input COMMAND camera_input_test)
  add_executable(wind_sway_test tests/WindSwayTest.cpp src/render/WindSway.cpp)
  target_include_directories(wind_sway_test PRIVATE include src)
  add_test(NAME wind_sway COMMAND wind_sway_test)
  add_executable(tree_field_test tests/TreeFieldTest.cpp src/render/TreeField.cpp)
  target_include_directories(tree_field_test PRIVATE include src)
  add_test(NAME tree_field COMMAND tree_field_test)
  add_executable(map_clip_test tests/MapClipTest.cpp src/render/MapClip.cpp)
  target_include_directories(map_clip_test PRIVATE include src)
  add_test(NAME map_clip COMMAND map_clip_test)
  add_executable(material_policy_test tests/MaterialPolicyTest.cpp src/render/MaterialPolicy.cpp)
  target_include_directories(material_policy_test PRIVATE src)
  target_compile_definitions(material_policy_test PRIVATE CAELUM_DATA_DIR="${PROJECT_SOURCE_DIR}/data")
  add_test(NAME material_policy COMMAND material_policy_test)
  add_executable(material_loading_test tests/MaterialLoadingTest.cpp src/third_party/tiny_obj_loader.cpp)
  target_include_directories(material_loading_test PRIVATE include)
  add_test(NAME material_loading COMMAND material_loading_test)
  add_executable(pilot_asset_test tests/PilotAssetTest.cpp src/third_party/tiny_obj_loader.cpp)
  target_include_directories(pilot_asset_test PRIVATE include)
  add_test(NAME pilot_asset COMMAND pilot_asset_test ${PROJECT_SOURCE_DIR}/data/pilot)
  add_executable(pilot_crew_test tests/PilotCrewTest.cpp src/aircraft/PilotCrew.cpp src/aircraft/AircraftCatalog.cpp)
  target_include_directories(pilot_crew_test PRIVATE include src)
  add_test(NAME pilot_crew COMMAND pilot_crew_test)
  add_executable(pilot_fit_test tests/PilotFitTest.cpp src/aircraft/PilotCrew.cpp src/aircraft/AircraftCatalog.cpp src/third_party/tiny_obj_loader.cpp)
  target_include_directories(pilot_fit_test PRIVATE include src)
  add_test(NAME pilot_fit COMMAND pilot_fit_test ${PROJECT_SOURCE_DIR}/data)
  add_executable(propeller_test tests/PropellerTest.cpp src/aircraft/Propeller.cpp src/aircraft/AircraftCatalog.cpp src/third_party/tiny_obj_loader.cpp)
  target_include_directories(propeller_test PRIVATE include src)
  add_test(NAME propeller COMMAND propeller_test ${PROJECT_SOURCE_DIR}/data)
  find_program(CAELUM_TEST_PYTHON NAMES python3 python)
  if(CAELUM_TEST_PYTHON)
    add_test(NAME base_terrain COMMAND ${CAELUM_TEST_PYTHON} ${PROJECT_SOURCE_DIR}/data/rio/tools/test_base_terrain.py)
  endif()
endif()

if(WIN32)

  if(MINGW)

    # Aqui tentamos descobrir qual libc do Widows está sendo usada
    # pelo compilador MinGW: msvcrt (antiga) ou ucrt (nova). Também
    # diferenciamos entre um compilador 32-bits (antigo) ou 64-bits.
    # Para isso, buscamos pela ocorrência de algumas strings
    # específicas no output do comando "-v" do GCC, que lista os
    # parâmetros de configuração do compilador.
    # TODO: Testar com compilador llvm/clang.
    execute_process(
      COMMAND ${CMAKE_CXX_COMPILER} "-v"
      ERROR_VARIABLE  COMPILER_VERSION_OUTPUT
      RESULT_VARIABLE COMPILER_VERSION_RESULT
    )

    if (COMPILER_VERSION_RESULT EQUAL 0)
      # NOTE: É importante que o primeiro teste seja buscando pela
      # string ucrt64 no output do compilador, pois a string "mingw64"
      # sempre aparece no output (mesmo quando ucrt64 é a libc utilizada).
      if (COMPILER_VERSION_OUTPUT MATCHES "ucrt64")
        set(LIBGLFW ${PROJECT_SOURCE_DIR}/lib-ucrt-64/libglfw3.a)
      elseif (COMPILER_VERSION_OUTPUT MATCHES "mingw64")
        set(LIBGLFW ${PROJECT_SOURCE_DIR}/lib-mingw-64/libglfw3.a)
      else()
        set(LIBGLFW ${PROJECT_SOURCE_DIR}/lib-mingw-32/libglfw3.a)
      endif()
    else()
      message(FATAL_ERROR "Failed to get MinGW compiler version.")
    endif()

  elseif(MSVC)
    set(LIBGLFW ${PROJECT_SOURCE_DIR}/lib-vc2022/glfw3.lib)
  else()
    message(FATAL_ERROR "This CMakeLists.txt file only supports MINGW or MSVC toolchain on Windows.")
  endif()

  message(STATUS "LIBGLFW = ${LIBGLFW}")

  target_link_libraries(${EXECUTABLE_NAME} ${LIBGLFW} gdi32 opengl32)

  if(MINGW)
    # AI-assisted: put the GCC runtime (libstdc++, libgcc, winpthread) inside
    # main.exe, so it runs outside MSYS2 (Explorer, a USB drive, the lab PC)
    # without copying DLLs next to it.
    target_link_libraries(${EXECUTABLE_NAME} -static)
  endif()

elseif(UNIX)

  target_compile_options(${EXECUTABLE_NAME} PRIVATE -Wall -Wno-unused-function)

  # Add custom target for 'run'
  add_custom_target(run
      COMMAND ${CMAKE_COMMAND} -E chdir ${CMAKE_RUNTIME_OUTPUT_DIRECTORY} ./main
      DEPENDS main
      USES_TERMINAL
  )

  find_package(OpenGL REQUIRED)
  find_package(X11 REQUIRED)
  find_library(MATH_LIBRARY m)
  set(THREADS_PREFER_PTHREAD_FLAG ON)
  find_package(Threads REQUIRED)
  target_link_libraries(${EXECUTABLE_NAME}
    ${CMAKE_DL_LIBS}
    ${MATH_LIBRARY}
    ${PROJECT_SOURCE_DIR}/lib-linux/libglfw3.a
    ${CMAKE_THREAD_LIBS_INIT}
    ${OPENGL_LIBRARIES}
    ${X11_LIBRARIES}
    ${X11_Xrandr_LIB}
    ${X11_Xcursor_LIB}
    ${X11_Xinerama_LIB}
  )

endif()
