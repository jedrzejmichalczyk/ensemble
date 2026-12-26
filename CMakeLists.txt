cmake_minimum_required(VERSION 3.24)
project(ensemble VERSION 0.2.0 LANGUAGES C CXX)      # raise it with every release: players see it, and saved games know it

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()

option(ENSEMBLE_GAME "Build the game client (needs the GPU dependencies)" ON)
option(ENSEMBLE_SANITIZE "Address + UB sanitizers" OFF)

add_library(warnings INTERFACE)
if(MSVC)
  target_compile_options(warnings INTERFACE /W4 /permissive- /utf-8)
  target_compile_definitions(warnings INTERFACE _CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
  target_compile_options(warnings INTERFACE -Wall -Wextra -Wshadow -Wno-missing-field-initializers)
endif()
if(ENSEMBLE_SANITIZE AND NOT MSVC)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

# --- Simulation: deterministic game rules. No graphics, no floats, no dependencies.
add_library(sim STATIC
  src/sim/map.cpp src/sim/land_valley.cpp src/sim/land_crossing.cpp src/sim/setup.cpp src/sim/valley.cpp src/sim/crossing.cpp src/sim/world.cpp src/sim/seasons.cpp src/sim/larder.cpp src/sim/nerve.cpp src/sim/hunt.cpp src/sim/culture.cpp src/sim/kin.cpp src/sim/neighbours.cpp src/sim/meeting.cpp src/sim/north.cpp src/sim/burial.cpp src/sim/orders.cpp src/sim/walk.cpp src/sim/body.cpp
  src/sim/work.cpp src/sim/combat.cpp src/sim/animals.cpp src/sim/physics.cpp src/sim/loose.cpp src/sim/ground.cpp src/sim/earth.cpp src/sim/march.cpp src/sim/bot.cpp src/sim/archive.cpp src/sim/shapes28.cpp src/sim/save.cpp src/sim/savefile.cpp src/sim/journal.cpp ${CMAKE_BINARY_DIR}/version.cpp)
target_include_directories(sim PUBLIC src)
add_custom_target(sim_version BYPRODUCTS ${CMAKE_BINARY_DIR}/version.cpp
  COMMAND ${CMAKE_COMMAND} -DSOURCE=${CMAKE_SOURCE_DIR} -DOUT=${CMAKE_BINARY_DIR}/version.cpp -DVERSION=${PROJECT_VERSION} -P ${CMAKE_SOURCE_DIR}/cmake/Version.cmake)
add_dependencies(sim sim_version)      # not "version": that is a library of Windows, and SDL links to it
target_link_libraries(sim PRIVATE warnings)

find_package(Threads REQUIRED)
if(EMSCRIPTEN)                            # a browser. The tests run in Node, with the files of this machine.
  add_link_options(-sALLOW_MEMORY_GROWTH=1 -sEXIT_RUNTIME=1)
  set(ENSEMBLE_NODE -sSTACK_SIZE=1MB -sNODERAWFS=1)
else()
  # The game in text, for playtests by agents and for balance statistics. See docs/PLAYTESTING.md.
  add_executable(playtest tools/playtest.cpp)
  target_link_libraries(playtest PRIVATE sim warnings Threads::Threads)
  add_executable(atlas tools/atlas.cpp)   # a whole land in one picture
  target_link_libraries(atlas PRIVATE sim warnings)
endif()

enable_testing()
add_executable(sim_tests tests/sim_tests.cpp)
target_link_libraries(sim_tests PRIVATE sim warnings)
target_link_options(sim_tests PRIVATE ${ENSEMBLE_NODE})
# Every case is its own process, so `ctest -j` spreads the long matches over all cores.
foreach(case fixed facing determinism trees fishing hunting building fallen fire cooking snow wildfire children crowds orders walls caves hides larder snares fever sleep courage beasts alarm winter cold wood kin age cousins mark meeting sun north further seals lamps tales gifts burial dying loot raids saving ranges packing falling journey replay silence embers undoing yards passing lake)
  add_test(NAME sim.${case} COMMAND sim_tests ${case})
endforeach()
add_executable(physics_tests tests/physics_tests.cpp)
target_link_libraries(physics_tests PRIVATE sim warnings)
target_link_options(physics_tests PRIVATE ${ENSEMBLE_NODE})
foreach(case trigonometry throws slopes knocks rest trunks boulders)
  add_test(NAME physics.${case} COMMAND physics_tests ${case})
endforeach()
add_executable(earth_tests tests/earth_tests.cpp)
target_link_libraries(earth_tests PRIVATE sim warnings)
target_link_options(earth_tests PRIVATE ${ENSEMBLE_NODE})
foreach(case terraces ditches frost pits roasting traps fences palisades loading listing nonsense)
  add_test(NAME earth.${case} COMMAND earth_tests ${case})
endforeach()
set_tests_properties(earth.listing earth.nonsense PROPERTIES TIMEOUT 300)      # the world once hung
add_executable(save_tests tests/save_tests.cpp)
target_link_libraries(save_tests PRIVATE sim warnings)
target_link_options(save_tests PRIVATE ${ENSEMBLE_NODE})
target_compile_definitions(save_tests PRIVATE TESTS_DIR="${CMAKE_SOURCE_DIR}/tests")
foreach(case names old unknown version)
  add_test(NAME save.${case} COMMAND save_tests ${case})
endforeach()
find_package(Python3 3.9 COMPONENTS Interpreter QUIET)
if(Python3_FOUND AND NOT CMAKE_CROSSCOMPILING)
  add_test(NAME lab COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/lab_tests.py $<TARGET_FILE:playtest>)
endif()
foreach(seed RANGE 1 8)
  add_test(NAME sim.thrive.${seed} COMMAND sim_tests thrive ${seed})
endforeach()

if(ENSEMBLE_GAME)
  include(cmake/Dependencies.cmake)
  include(cmake/Shaders.cmake)

  add_library(engine STATIC
    src/engine/host.cpp src/engine/gpu.cpp src/engine/mesh.cpp src/engine/sculpt.cpp src/engine/ui.cpp src/engine/letters.cpp src/engine/glyphs.cpp src/engine/audio.cpp
    src/engine/stb_impl.cpp)
  target_include_directories(engine PUBLIC src)
  target_link_libraries(engine PUBLIC SDL3::SDL3 glm::glm PRIVATE stb warnings)
  target_compile_definitions(engine PUBLIC GLM_FORCE_DEPTH_ZERO_TO_ONE GLM_ENABLE_EXPERIMENTAL)

  # Everything but the window and the loop, so that the tests can have it too.
  add_library(client STATIC
    src/game/scene.cpp src/game/score.cpp src/game/renderer.cpp src/game/crags.cpp src/game/soil.cpp src/game/hud.cpp src/game/hud_draw.cpp src/game/pointer.cpp
    src/game/people.cpp src/game/poses.cpp src/game/skeleton.cpp src/game/joints.cpp src/game/figure.cpp src/game/fuzz.cpp src/game/creature.cpp src/game/beasts.cpp src/game/nature.cpp src/game/growth.cpp src/game/carving.cpp src/game/dwellings.cpp src/game/works.cpp src/game/earthworks.cpp src/game/gear.cpp src/game/loose.cpp src/game/camp.cpp src/game/landmarks.cpp src/game/props.cpp
    src/game/land.cpp src/game/likeness.cpp src/game/theatre.cpp src/game/show.cpp
    src/game/tongue.cpp src/game/sounds.cpp src/game/soundscape.cpp)
  target_link_libraries(client PUBLIC engine sim Threads::Threads PRIVATE warnings)
  add_executable(ensemble src/game/main.cpp)
  target_link_libraries(ensemble PRIVATE client warnings)
  if(NOT EMSCRIPTEN)
    add_executable(client_tests tests/client_tests.cpp)
    target_link_libraries(client_tests PRIVATE client warnings)
    foreach(case portraits dark answers meeting)
      add_test(NAME client.${case} COMMAND client_tests ${case})
    endforeach()
  endif()

  ensemble_shaders(ensemble ${CMAKE_SOURCE_DIR}/shaders)
  if(EMSCRIPTEN)
    # One page with everything in it, so that it opens with a double click. JSPI lets the loop in main.cpp wait for the browser.
    file(GLOB fonts CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/assets/fonts/*)
    set_target_properties(ensemble PROPERTIES SUFFIX .html LINK_DEPENDS "${CMAKE_SOURCE_DIR}/web/page.html;${fonts};${ENSEMBLE_SHADERS}")
    target_link_options(ensemble PRIVATE -sJSPI=1 -sSTACK_SIZE=4MB -sSINGLE_FILE=1 -sEXPORTED_RUNTIME_METHODS=addRunDependency,removeRunDependency
      "SHELL:--shell-file ${CMAKE_SOURCE_DIR}/web/page.html"
      "SHELL:--embed-file ${CMAKE_SOURCE_DIR}/assets/fonts@/data/fonts" "SHELL:--embed-file ${ENSEMBLE_SHADER_DIR}@/data/shaders")
  else()
    set(ENSEMBLE_DATA $<TARGET_FILE_DIR:ensemble>/data)
    # A target of its own, so that editing only a shader also refreshes the copy beside the game.
    add_custom_target(data ALL
      COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets/fonts ${ENSEMBLE_DATA}/fonts
      COMMAND ${CMAKE_COMMAND} -E copy_directory ${ENSEMBLE_SHADER_DIR} ${ENSEMBLE_DATA}/shaders)
    add_dependencies(data shaders)
  endif()
endif()
