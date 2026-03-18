cmake_minimum_required(VERSION 3.24)

project(knot3dpp VERSION 0.1.0 LANGUAGES CXX)

include(CTest)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(KNOT3D_BUILD_GUI "Build the Qt/VTK GUI target" OFF)
option(KNOT3D_ENABLE_WARNINGS "Enable project warning flags" ON)
option(KNOT3D_ENABLE_SANITIZERS "Enable address/undefined sanitizers when supported" OFF)

if(DEFINED KNOT3DPP_BUILD_GUI)
  if(NOT KNOT3D_BUILD_GUI AND KNOT3DPP_BUILD_GUI)
    set(KNOT3D_BUILD_GUI ON)
  endif()
endif()

function(knot3dpp_configure_target target_name)
  if(KNOT3D_ENABLE_WARNINGS)
    if(MSVC)
      target_compile_options(${target_name} PRIVATE /W4 /permissive-)
    else()
      target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
  endif()

  if(KNOT3D_ENABLE_SANITIZERS)
    if(MSVC)
      target_compile_options(${target_name} PRIVATE /fsanitize=address)
      target_link_options(${target_name} PRIVATE /fsanitize=address)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
      target_compile_options(${target_name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
      target_link_options(${target_name} PRIVATE -fsanitize=address,undefined)
    else()
      message(WARNING "Sanitizers are not configured for compiler ${CMAKE_CXX_COMPILER_ID}")
    endif()
  endif()
endfunction()

function(knot3dpp_add_engine_test target_name)
  add_executable(${target_name} ${ARGN})
  target_link_libraries(${target_name} PRIVATE knot3d_engine)
  target_compile_definitions(${target_name} PRIVATE
    KNOT3DPP_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
  )
  knot3dpp_configure_target(${target_name})
  add_test(NAME ${target_name} COMMAND ${target_name})
endfunction()

find_package(Eigen3 REQUIRED NO_MODULE)
find_package(nlohmann_json REQUIRED)
find_package(CLI11 REQUIRED)

add_library(knot3d_engine
  src/pd_parser.cpp
  src/pd_conventions.cpp
  src/topology.cpp
  src/knot_builder.cpp
  src/crossing_change.cpp
  src/invariants.cpp
  src/hfk.cpp
  src/obstruction.cpp
  src/unknot.cpp
  src/layout_2d.cpp
  src/embedding_3d.cpp
  src/mesh_export.cpp
  services/compute_policy.cpp
  services/session_store.cpp
  services/export_service.cpp
  services/engine_facade.cpp
)

target_include_directories(knot3d_engine
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/services
)

target_link_libraries(knot3d_engine
  PUBLIC
    Eigen3::Eigen
    nlohmann_json::nlohmann_json
)

target_compile_features(knot3d_engine PUBLIC cxx_std_20)
knot3dpp_configure_target(knot3d_engine)

add_executable(knot3d
  cli/main.cpp
)

target_link_libraries(knot3d PRIVATE knot3d_engine CLI11::CLI11)
target_compile_definitions(knot3d PRIVATE
  KNOT3DPP_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)
knot3dpp_configure_target(knot3d)

if(BUILD_TESTING)
  knot3dpp_add_engine_test(knot3d_parser_test
    tests/pd_parser_test.cpp
  )

  knot3dpp_add_engine_test(knot3d_pd_conventions_test
    tests/pd_conventions_test.cpp
  )

  knot3dpp_add_engine_test(knot3d_topology_test
    tests/topology_test.cpp
  )

  knot3dpp_add_engine_test(knot3d_engine_facade_test
    tests/engine_facade_test.cpp
  )

  knot3dpp_add_engine_test(knot3d_invariants_test
    tests/invariants_test.cpp
  )

  knot3dpp_add_engine_test(knot3d_session_store_test
    tests/session_store_test.cpp
  )

  knot3dpp_add_engine_test(knot3d_compute_policy_test
    tests/compute_policy_test.cpp
  )

  knot3dpp_add_engine_test(knot3d_hfk_test
    tests/hfk_test.cpp
  )

  knot3dpp_add_engine_test(knot3d_unknot_test
    tests/unknot_test.cpp
  )

  add_executable(knot3d_cli_integration_test
    tests/cli_integration_test.cpp
  )

  target_link_libraries(knot3d_cli_integration_test PRIVATE knot3d_engine)

  target_compile_definitions(knot3d_cli_integration_test PRIVATE
    KNOT3DPP_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
  )
  knot3dpp_configure_target(knot3d_cli_integration_test)

  add_test(
    NAME knot3d_cli_integration_test
    COMMAND knot3d_cli_integration_test $<TARGET_FILE:knot3d>
  )
endif()

install(TARGETS knot3d
  RUNTIME DESTINATION bin
)

install(DIRECTORY examples/
  DESTINATION share/knot3dpp/examples
)

if(KNOT3D_BUILD_GUI)
  find_package(Qt6 REQUIRED COMPONENTS Core Widgets OpenGLWidgets Svg)
  find_package(VTK REQUIRED COMPONENTS
    CommonCore
    CommonDataModel
    FiltersCore
    FiltersSources
    GUISupportQt
    InteractionStyle
    InteractionWidgets
    RenderingAnnotation
    RenderingCore
    RenderingOpenGL2
  )

  add_executable(knot3d_gui
    gui/main_gui.cpp
    gui/main_window.cpp
    gui/interactive_knot_view_widget.cpp
    gui/svg_diagram_widget.cpp
    gui/workbench_support.cpp
    gui/theme.cpp
  )

  target_link_libraries(knot3d_gui PRIVATE
    knot3d_engine
    Qt6::Core
    Qt6::Widgets
    Qt6::OpenGLWidgets
    Qt6::Svg
    ${VTK_LIBRARIES}
  )

  target_compile_definitions(knot3d_gui PRIVATE
    KNOT3DPP_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
  )
  knot3dpp_configure_target(knot3d_gui)

  vtk_module_autoinit(TARGETS knot3d_gui MODULES ${VTK_LIBRARIES})

  install(TARGETS knot3d_gui
    RUNTIME DESTINATION bin
  )
endif()
