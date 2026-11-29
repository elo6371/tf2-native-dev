# ---------------------------------------------------------------------------
# R1-c (2026-11-29): the HLTV / player chase camera unit probe.
#
# Split out of native/CMakeLists.txt for the same reason as
# tf2-probes-collision.cmake: the include() order in ../CMakeLists.txt is the
# NMAKE build order, so a separate module keeps that order visible.
#
# Targets defined here: hltv_camera_probe, hltv_camera_d48_probe
#
# Unlike collision_world_probe this one needs nothing external -- no demo, no
# map, no [DA] binary, no python -- because src/hltv_camera.cpp takes its hull
# trace through an injected callback. It is still not in TF2_WX_DEFAULT_TARGETS
# (the default tier is the product build, not the contracts), but it is cheap
# enough for any tier that wants it.
# ---------------------------------------------------------------------------
add_executable(hltv_camera_probe tools/hltv_camera_test.cpp)
target_link_libraries(hltv_camera_probe PRIVATE tf2_core)
target_include_directories(hltv_camera_probe PRIVATE include)
set_target_properties(hltv_camera_probe PROPERTIES WIN32_EXECUTABLE OFF)

# D-48 supplementary checks. Its own main() is why it is its own target: the R1-b
# test file already answers for its own 1065-check count, and folding these cases into
# it would move that number every time a D-48 case lands. A test binary with no target
# is a compile check wearing a test's name -- nothing in any gate would run it.
add_executable(hltv_camera_d48_probe tools/hltv_camera_d48_test.cpp)
target_link_libraries(hltv_camera_d48_probe PRIVATE tf2_core)
target_include_directories(hltv_camera_d48_probe PRIVATE include)
set_target_properties(hltv_camera_d48_probe PROPERTIES WIN32_EXECUTABLE OFF)
