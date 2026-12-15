add_executable(pattern_scan_test pattern_scan_test.cpp ../src/pattern_scan.cpp)
target_include_directories(pattern_scan_test PRIVATE ../src)
add_test(NAME pattern_scan COMMAND pattern_scan_test)

# Stand-in for the game. It has to be called WDC.exe because the mod looks for that module.
add_executable(fake_game fake_game.cpp)
set_target_properties(fake_game PROPERTIES OUTPUT_NAME WDC)
add_dependencies(fake_game TWDUltrawideFix)

foreach(scenario patches duplicate missing disabled no_ini late)
    add_test(NAME fake_game_${scenario}
             COMMAND fake_game ${scenario} "$<TARGET_FILE:TWDUltrawideFix>"
                     "${CMAKE_CURRENT_BINARY_DIR}/run_${scenario}")
    set_tests_properties(fake_game_${scenario} PROPERTIES TIMEOUT 30)
endforeach()
