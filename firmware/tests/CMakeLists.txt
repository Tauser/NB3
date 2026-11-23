# Host tests for the pure C17 cores in main/core. Built with the host
# compiler, no ESP-IDF involved:
#   cmake -S tests -B build-host-tests
#   cmake --build build-host-tests
#   ctest --test-dir build-host-tests --output-on-failure
cmake_minimum_required(VERSION 3.16)
project(nb3_host_tests C CXX)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Werror -pedantic)

set(CORE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../main/core)

enable_testing()

function(nb_host_test name)
    add_executable(${name} ${name}.c ${ARGN})
    target_include_directories(${name} PRIVATE ${CORE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    if(NOT MSVC)
        target_link_libraries(${name} PRIVATE m)
    endif()
    add_test(NAME ${name} COMMAND ${name})
endfunction()

nb_host_test(test_expression ${CORE_DIR}/nb_expression.c)
nb_host_test(test_arbiter ${CORE_DIR}/nb_arbiter.c ${CORE_DIR}/nb_expression.c)
nb_host_test(test_touch ${CORE_DIR}/nb_touch.c)
nb_host_test(test_imu ${CORE_DIR}/nb_imu.c)
nb_host_test(test_body ${CORE_DIR}/nb_body.c)
nb_host_test(test_led_anim ${CORE_DIR}/nb_led_anim.c)
nb_host_test(test_avatar ${CORE_DIR}/nb_avatar.c)
nb_host_test(test_gaze ${CORE_DIR}/nb_gaze.c)
nb_host_test(test_initiative ${CORE_DIR}/nb_initiative.c)
nb_host_test(test_energy ${CORE_DIR}/nb_energy.c ${CORE_DIR}/nb_initiative.c)
nb_host_test(test_arc ${CORE_DIR}/nb_arc.c ${CORE_DIR}/nb_avatar.c ${CORE_DIR}/nb_expression.c)
nb_host_test(test_face_link ${CORE_DIR}/nb_face_link.c ${CORE_DIR}/nb_avatar.c
             ${CORE_DIR}/nb_arbiter.c ${CORE_DIR}/nb_expression.c)
nb_host_test(test_mood ${CORE_DIR}/nb_mood.c)
nb_host_test(test_affect ${CORE_DIR}/nb_affect.c ${CORE_DIR}/nb_expression.c)
nb_host_test(test_overlay ${CORE_DIR}/nb_overlay.c)
nb_host_test(test_overlay_anchor ${CORE_DIR}/nb_overlay_anchor.c)
nb_host_test(test_turn ${CORE_DIR}/nb_turn.c)
nb_host_test(test_panel_files ${CORE_DIR}/nb_panel_files.c)
nb_host_test(test_panel_auth ${CORE_DIR}/nb_panel_auth.c)
nb_host_test(test_led_settings ${CORE_DIR}/nb_led_settings.c)
nb_host_test(test_clock ${CORE_DIR}/nb_clock.c)
nb_host_test(test_store ${CORE_DIR}/nb_store.c)
nb_host_test(test_json ${CORE_DIR}/nb_json.c)
nb_host_test(test_memory ${CORE_DIR}/nb_memory.c ${CORE_DIR}/nb_json.c ${CORE_DIR}/nb_clock.c
             ${CORE_DIR}/nb_store.c)
nb_host_test(test_head_gesture ${CORE_DIR}/nb_head_gesture.c)
nb_host_test(test_head_follow ${CORE_DIR}/nb_head_follow.c)
nb_host_test(test_link ${CORE_DIR}/nb_link.c)
nb_host_test(test_net_diag ${CORE_DIR}/nb_net_diag.c)
nb_host_test(test_reminder ${CORE_DIR}/nb_reminder.c ${CORE_DIR}/nb_clock.c)
nb_host_test(test_drift ${CORE_DIR}/nb_drift.c ${CORE_DIR}/nb_memory.c ${CORE_DIR}/nb_json.c
             ${CORE_DIR}/nb_clock.c ${CORE_DIR}/nb_personality.c ${CORE_DIR}/nb_affect.c
             ${CORE_DIR}/nb_expression.c)
nb_host_test(test_personality ${CORE_DIR}/nb_personality.c ${CORE_DIR}/nb_affect.c
             ${CORE_DIR}/nb_expression.c)
nb_host_test(test_behavior ${CORE_DIR}/nb_behavior.c ${CORE_DIR}/nb_arbiter.c
             ${CORE_DIR}/nb_expression.c)
nb_host_test(test_pcm_ring ${CORE_DIR}/nb_pcm_ring.c)
nb_host_test(test_panic_record ${CORE_DIR}/nb_panic_record.c)
nb_host_test(test_conv_led ${CORE_DIR}/nb_conv_led.c ${CORE_DIR}/nb_mood.c)
nb_host_test(test_scs ${CORE_DIR}/nb_scs.c)
nb_host_test(test_motion_safety ${CORE_DIR}/nb_motion_safety.c)
nb_host_test(test_bus_backoff ${CORE_DIR}/nb_bus_backoff.c)
nb_host_test(test_banner ${CORE_DIR}/nb_banner.c)
nb_host_test(test_boot ${CORE_DIR}/nb_boot_seq.c ${CORE_DIR}/nb_boot_render.c)
nb_host_test(test_hpf ${CORE_DIR}/nb_hpf.c)
nb_host_test(test_wake_detect ${CORE_DIR}/nb_wake_detect.c)
nb_host_test(test_talk_origin ${CORE_DIR}/nb_talk_origin.c)
nb_host_test(test_talk_log ${CORE_DIR}/nb_talk_log.c ${CORE_DIR}/nb_talk_origin.c)
nb_host_test(test_listen_idle ${CORE_DIR}/nb_listen_idle.c)
nb_host_test(test_spk_ref ${CORE_DIR}/nb_spk_ref.c)
nb_host_test(test_web_search ${CORE_DIR}/nb_web_search.c ${CORE_DIR}/nb_json.c)
nb_host_test(test_barge_gate ${CORE_DIR}/nb_barge_gate.c)
nb_host_test(test_gap_bridge ${CORE_DIR}/nb_gap_bridge.c)
nb_host_test(test_uplink_stats ${CORE_DIR}/nb_uplink_stats.c)
nb_host_test(test_output_activity ${CORE_DIR}/nb_output_activity.c)

add_executable(test_voice_pipeline test_voice_pipeline.cc
    ../main/voice/barge_in_filter.cc ${CORE_DIR}/nb_barge_gate.c)
target_include_directories(test_voice_pipeline PRIVATE ${CORE_DIR} . stubs ../main)
if(NOT MSVC)
    target_link_libraries(test_voice_pipeline PRIVATE m)
endif()
add_test(NAME test_voice_pipeline COMMAND test_voice_pipeline)
