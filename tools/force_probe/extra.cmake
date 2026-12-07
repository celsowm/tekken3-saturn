# Added through LibSaturn's game-agnostic LIBSATURN_HARNESS_EXTRA_CMAKE hook.
add_executable(force_probe "${CMAKE_CURRENT_LIST_DIR}/probe_main.cpp")
target_include_directories(force_probe PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(force_probe PRIVATE ymir::ymir-core)
target_compile_features(force_probe PRIVATE cxx_std_20)
