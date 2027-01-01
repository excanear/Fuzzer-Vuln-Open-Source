add_library(instrumentation STATIC instrumentation/instrumentation.c)

add_library(engine STATIC
    engine/config.cpp
    engine/coverage_collector.cpp
    engine/crash_detector.cpp
    engine/fuzzer_engine.cpp
    engine/input_scheduler.cpp
    engine/mutator_api.cpp
    mutators/arithmetic_mutator.c
    mutators/bitflip_mutator.c
    mutators/byteflip_mutator.c
    mutators/dictionary_mutator.c
    mutators/mutator_api.c
    mutators/random_byte_mutator.c
    mutators/splicing_mutator.c
    ui/gui_ui.cpp
    ui/text_ui.cpp
)
target_link_libraries(engine PUBLIC instrumentation user32)

add_executable(fuzzer_engine main.cpp)
target_link_libraries(fuzzer_engine engine)

add_executable(gui_app WIN32 main_gui.cpp)
target_link_libraries(gui_app engine comctl32 comdlg32 ole32 shell32)

add_executable(example_target ../example_target.c)
target_link_libraries(example_target instrumentation)
