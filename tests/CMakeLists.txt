include(FetchContent)

FetchContent_Declare(Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.7.1)
FetchContent_MakeAvailable(Catch2)

list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
include(Catch)

add_executable(wh_tests
    core/core_types_test.cpp
    core/hash_test.cpp
    core/phase_offset_test.cpp
    core/utf8_test.cpp
    core/update_check_test.cpp
    core/file_dialog_pause_test.cpp
    graph/graph_test.cpp
    graph/graph_topology_test.cpp
    graph/node_group_test.cpp
    graph/node_registry_test.cpp
    graph/parameter_resolve_test.cpp
    graph/port_type_test.cpp
    graph/node_docking_test.cpp
    graph/node_placement_test.cpp
    graph/port_family_test.cpp
    geometry/mesh_io_test.cpp
    geometry/distance_field_test.cpp
    geometry/svg_shape_test.cpp
    values/cpu_kernel_test.cpp
    values/value_evaluator_test.cpp
    values/value_store_test.cpp
    values/tempo_clock_test.cpp
    compiler/field_compiler_test.cpp
    audio/analyzer_test.cpp
    audio/audio_input_test.cpp
    audio/onset_test.cpp
    audio/onset_node_test.cpp
    audio/audio_nodes_test.cpp
    audio/monitor_test.cpp
    audio/audio_wave_test.cpp
    audio/audio_merged_nodes_test.cpp
    audio/audio_store_test.cpp
    audio/wav_test.cpp
    compiler/field_inputs_test.cpp
    compiler/node_definition_test.cpp
    compiler/parameter_layout_test.cpp
    compiler/phase_compile_test.cpp
    compiler/phase_tracker_test.cpp
    compiler/shader_names_test.cpp
    compiler/snippet_expander_test.cpp
    input/dmx_nodes_test.cpp
    input/dmx_packets_test.cpp
    input/dmx_receiver_test.cpp
    input/dmx_store_test.cpp
    midi/midi_learn_test.cpp
    midi/midi_nodes_test.cpp
    midi/midi_test.cpp
    midi/midi_clock_test.cpp
    nodes/builtin_nodes_test.cpp
    nodes/cells_auto_test.cpp
    nodes/pong_test.cpp
    nodes/node_audit_test.cpp
    nodes/volume_nodes_test.cpp
    nodes/perf_bench_test.cpp
    nodes/example_projects_test.cpp
    nodes/text_node_test.cpp
    nodes/svg_shape_node_test.cpp
    nodes/mesh_node_test.cpp
    nodes/sequence_nodes_test.cpp
    nodes/divide_node_test.cpp
    nodes/tempo_node_test.cpp
    nodes/dmx_out_nodes_test.cpp
    nodes/builtin_values_test.cpp
    nodes/color_values_test.cpp
    nodes/value_integration_test.cpp
    engine/frame_clocks_test.cpp
    engine/latest_frame_mailbox_test.cpp
    engine/readback_ring_test.cpp
    engine/render_engine_test.cpp
    gpu/wgsl_bindings_test.cpp
    executor/canvas_render_stage_test.cpp
    executor/canvas_shader_test.cpp
    executor/canvas_stage_graph_test.cpp
    executor/phase_continuity_test.cpp
    executor/sampling_render_stage_test.cpp
    executor/background_compile_test.cpp
    executor/sampling_shader_test.cpp
    mapping/fixture_test.cpp
    mapping/fixture_pose_test.cpp
    mapping/layout_test.cpp
    mapping/point_import_test.cpp
    mapping/projection_test.cpp
    mapping/region_edit_test.cpp
    mapping/wiring_test.cpp
    output/artnet_test.cpp
    output/color_encoder_test.cpp
    output/ddp_test.cpp
    output/output_pipeline_test.cpp
    output/output_plan_test.cpp
    output/patch_space_test.cpp
    output/patch_protocol_test.cpp
    output/output_worker_test.cpp
    output/sent_dmx_store_test.cpp
    output/sacn_test.cpp
    output/udp_sender_test.cpp
    preview/gizmo_test.cpp
    preview/fixture_snap_test.cpp
    preview/grid_test.cpp
    preview/png_test.cpp
    preview/preview_test.cpp
    preview/view_test.cpp
    preview/view3d_test.cpp
    preview/wiring_test.cpp
    project/project_projection_test.cpp
    project/project_test.cpp
    project/project_library_test.cpp
    project/project_legacy_test.cpp
    project/project_destinations_test.cpp
    project/cue_test.cpp
    project/live_grid_test.cpp
    project/node_group_file_test.cpp
    project/output_target_test.cpp
    fuzz/parser_fuzz_test.cpp
    fuzz/player_ops_fuzz_test.cpp
    i18n/po_catalog_test.cpp
    runtime/audio_usage_test.cpp
    runtime/cli_summary_test.cpp
    runtime/graph_layout_test.cpp
    runtime/player_layout_test.cpp
    runtime/player_dmxpatch_test.cpp
    runtime/session_empty_stage_dmx_test.cpp
    runtime/player_noop_edit_test.cpp
    runtime/live_dmx_test.cpp
    runtime/player_targets_test.cpp
    runtime/player_arrange_test.cpp
    runtime/player_projection_test.cpp
    runtime/player_types_test.cpp
    runtime/dmx_usage_test.cpp
    runtime/dmx_output_usage_test.cpp
    runtime/dmx_listener_test.cpp
    runtime/player_dmx_listener_test.cpp
    runtime/node_catalog_test.cpp
    runtime/color_pick_test.cpp
    runtime/master_dmx_test.cpp
    runtime/cue_runner_test.cpp
    runtime/player_cues_test.cpp
    runtime/node_bypass_test.cpp
    runtime/auto_count_test.cpp
    runtime/preview_after_fixture_test.cpp
    runtime/node_docking_player_test.cpp
    runtime/strict_inputs_test.cpp
    runtime/node_clipboard_test.cpp
    runtime/output_duplicate_test.cpp
    runtime/start_template_test.cpp
    runtime/node_display_name_test.cpp
    runtime/node_defaults_test.cpp
    runtime/point_file_test.cpp
    runtime/operator_controls_test.cpp
    runtime/node_preset_test.cpp
    runtime/benchmark_test.cpp
    runtime/benchmark_gpu_target_test.cpp
    runtime/benchmark_report_test.cpp
    runtime/benchmark_files_test.cpp
    runtime/benchmark_args_test.cpp
    runtime/live_decks_test.cpp
    runtime/live_bindings_test.cpp
    runtime/live_flash_test.cpp
    runtime/live_split_preview_test.cpp
    runtime/look_thumbnail_test.cpp
    runtime/live_grid_test.cpp
    runtime/live_cells_test.cpp
    runtime/live_overlay_test.cpp
    runtime/live_edit_test.cpp
    runtime/live_workbench_test.cpp
    runtime/player_tempo_test.cpp
    runtime/live_manual_fade_test.cpp
    runtime/midi_live_test.cpp
    runtime/cue_controls_test.cpp
    runtime/cue_preview_test.cpp
    runtime/player_live_test.cpp
    runtime/player_edit_test.cpp
    runtime/player_groups_test.cpp
    runtime/live_signals_test.cpp
    runtime/player_test.cpp
    runtime/session_test.cpp
    runtime/test_pattern_test.cpp)

target_include_directories(wh_tests PRIVATE support)

target_link_libraries(wh_tests PRIVATE
    whitehole::core
    whitehole::gpu
    whitehole::graph
    whitehole::i18n
    whitehole::values
    whitehole::input
    whitehole::audio
    whitehole::midi
    whitehole::geometry
    whitehole::compiler
    whitehole::nodes
    whitehole::engine
    whitehole::executor
    whitehole::mapping
    whitehole::output
    whitehole::preview
    whitehole::project
    whitehole::runtime
    wh_warnings
    Catch2::Catch2WithMain)

target_include_directories(wh_tests PRIVATE "${PROJECT_SOURCE_DIR}/apps/whitehole_cli")
target_sources(wh_tests PRIVATE "${PROJECT_SOURCE_DIR}/apps/whitehole_cli/cli_options.cpp")
target_include_directories(wh_tests PRIVATE "${PROJECT_SOURCE_DIR}/apps/benchmark_run")
target_sources(wh_tests PRIVATE "${PROJECT_SOURCE_DIR}/apps/benchmark_run/benchmark_files.cpp")
target_include_directories(wh_tests PRIVATE "${PROJECT_SOURCE_DIR}/apps/whitehole_benchmark")
target_sources(wh_tests PRIVATE "${PROJECT_SOURCE_DIR}/apps/whitehole_benchmark/benchmark_args.cpp")

if(WIN32)
    target_link_libraries(wh_tests PRIVATE ws2_32)
endif()

if(WIN32)
    # Die Testnamen enthalten Umlaute; catch_discover_tests reicht sie unter Windows über die
    # Kommandozeile falsch kodiert weiter. Darum läuft das Programm dort als Ganzes.
    add_test(NAME wh_tests COMMAND wh_tests)
else()
    catch_discover_tests(wh_tests)
endif()

# Tests auf einer echten GPU (oder einem Software-Adapter): nur mit WHITEHOLEFX_WEBGPU=ON.
# Ohne Adapter werden sie übersprungen.
if(TARGET wh_gpu_webgpu)
    add_executable(wh_gpu_tests
        gpu_device/node_catalog_on_device_test.cpp
        gpu_device/generators1d_on_device_test.cpp
        gpu_device/spectrum_on_device_test.cpp
        gpu_device/benchmark_on_device_test.cpp
        gpu_device/node_patterns_on_device_test.cpp
        gpu_device/spark_nodes_on_device_test.cpp
        gpu_device/maze_node_on_device_test.cpp
        gpu_device/phase_on_device_test.cpp
        gpu_device/cells_auto_on_device_test.cpp
        gpu_device/expanding_on_device_test.cpp
        gpu_device/pong_display_on_device_test.cpp
        gpu_device/text_on_device_test.cpp
        gpu_device/svg_shape_on_device_test.cpp
        gpu_device/mesh_on_device_test.cpp
        gpu_device/text_session_on_device_test.cpp
        gpu_device/warps_on_device_test.cpp
        gpu_device/volume_on_device_test.cpp
        gpu_device/session_on_device_test.cpp
        gpu_device/split_preview_on_device_test.cpp
        gpu_device/projection_on_device_test.cpp
        gpu_device/sampling_on_device_test.cpp
        gpu_device/stage_on_device_test.cpp
        gpu_device/webgpu_device_test.cpp
        gpu_device/webgpu_async_pipeline_test.cpp)
    target_include_directories(wh_gpu_tests PRIVATE support)
    target_link_libraries(wh_gpu_tests PRIVATE
        wh_gpu_webgpu
        whitehole::core
        whitehole::graph
        whitehole::values
        whitehole::compiler
        whitehole::nodes
        whitehole::executor
        whitehole::mapping
        whitehole::project
        whitehole::runtime
        wh_warnings
        Catch2::Catch2WithMain)
    wh_copy_wgpu_dll(wh_gpu_tests)
    if(WIN32)
        add_test(NAME wh_gpu_tests COMMAND wh_gpu_tests)
    else()
        catch_discover_tests(wh_gpu_tests)
    endif()
endif()

if(WHITEHOLEFX_BUILD_BENCH)
    # Zeitmessung ohne Tests: cmake -DWHITEHOLEFX_BUILD_BENCH=ON -DCMAKE_BUILD_TYPE=Release, dann wh_bench starten.
    add_executable(wh_bench bench/bench.cpp)
    target_link_libraries(wh_bench PRIVATE whitehole::mapping whitehole::preview wh_warnings)
endif()
