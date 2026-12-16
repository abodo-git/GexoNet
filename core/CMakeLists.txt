cmake_minimum_required(VERSION 3.20)
project(GexoNetCore C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Portable logic: measurement math, event decoding, process registry.
# Builds and tests on any host, including the Linux CI used during development.
add_library(gx_logic STATIC
  src/common/aggregator.cpp
  src/common/adapter_day.cpp
  src/common/rule_name.cpp
  src/common/appearance.cpp
  src/common/etw_decode.cpp
  src/common/file_paths.cpp
  src/common/local_day.cpp
  src/common/limits.cpp
  src/common/pid_registry.cpp
  src/common/rate_window.cpp
  src/common/speed_meter.cpp
  src/common/widget_geometry.cpp
)
target_include_directories(gx_logic PUBLIC include src)
if(MSVC)
  target_compile_options(gx_logic PRIVATE /W4 /permissive-)
else()
  target_compile_options(gx_logic PRIVATE -Wall -Wextra)
endif()

# SQLite, compiled into the core from the amalgamation as the plan says.
add_library(gx_sqlite STATIC third_party/sqlite3.c)
target_include_directories(gx_sqlite PUBLIC third_party)
target_compile_definitions(gx_sqlite PRIVATE
  SQLITE_THREADSAFE=1
  SQLITE_DQS=0
  SQLITE_OMIT_LOAD_EXTENSION
  SQLITE_DEFAULT_WAL_SYNCHRONOUS=1)
if(NOT MSVC)
  target_compile_options(gx_sqlite PRIVATE -w)
endif()

add_library(gx_store STATIC src/store/db.cpp)
target_link_libraries(gx_store PUBLIC gx_logic gx_sqlite)

# Windows-only core: ETW consumer, adapter counters, process mapping, C ABI.
if(WIN32)
  add_library(gx_core SHARED
    src/api/api.cpp
    src/win/adapter_sampler.cpp
    src/win/etw_consumer.cpp
    src/win/desktop_settings.cpp
    src/win/desktop_settings.cpp
    src/win/firewall.cpp
    src/win/notify.cpp
    src/win/process_map.cpp
  )
  target_link_libraries(gx_core PRIVATE gx_logic gx_store advapi32 iphlpapi ole32 oleaut32 version)
  target_compile_definitions(gx_core PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0601 GEXONET_CORE_BUILD)
  if(MSVC)
    target_compile_options(gx_core PRIVATE /W4 /permissive-)
  endif()

  # Firewall probe: applies, lists and removes a rule so CI can show the state
  # before and after instead of asserting that a call succeeded.
  add_executable(gx_firewall_probe tools/gx_firewall_probe.cpp src/win/firewall.cpp)
  target_include_directories(gx_firewall_probe PRIVATE src)
  target_link_libraries(gx_firewall_probe PRIVATE ole32 oleaut32)
  target_compile_definitions(gx_firewall_probe PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)

  # Proves the rectangle is actually on screen: launches the app and counts the
  # topmost frameless windows it owns.
  add_executable(gx_window_probe tools/gx_window_probe.cpp)
  target_link_libraries(gx_window_probe PRIVATE user32)
  # The probe reads the published counters with the same key matcher the tests
  # cover, instead of its own copy of that logic.
  target_include_directories(gx_window_probe PRIVATE src)

  # Proves the card's text is shaped and laid out right to left, by comparing
  # DirectWrite's glyph count with GDI's one-glyph-per-character answer.
  add_executable(gx_text_probe tools/gx_text_probe.cpp src/win/text_shaping.cpp src/win/card_text.cpp)
  target_include_directories(gx_text_probe PRIVATE src)
  target_link_libraries(gx_text_probe PRIVATE dwrite)
  target_compile_definitions(gx_text_probe PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)

  # Exercises the logon task the installer creates, which is the only elevated
  # way the meter starts.
  add_executable(gx_task_probe tools/gx_task_probe.cpp)
  target_include_directories(gx_task_probe PRIVATE src)

  # Measurement probe: produces the M1 gate numbers on a real Windows machine.
  add_executable(gx_probe
    tools/gx_probe.cpp
    src/win/adapter_sampler.cpp
    src/win/etw_consumer.cpp
    src/win/process_map.cpp
  )
  target_link_libraries(gx_probe PRIVATE gx_logic advapi32 iphlpapi ole32 oleaut32 version)
  target_compile_definitions(gx_probe PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0601)
  if(MSVC)
    target_compile_options(gx_probe PRIVATE /W4 /permissive-)
  endif()
endif()


# On a non-Windows development machine, compile the Windows files' fallback
# branches plus the ABI shell. Nothing here can sample, but it type-checks the
# C ABI and proves the guards behave instead of crashing.
if(NOT WIN32)
  add_library(gx_core_stub STATIC
    src/api/api.cpp
    src/win/adapter_sampler.cpp
    src/win/etw_consumer.cpp
    src/win/desktop_settings.cpp
    src/win/desktop_settings.cpp
    src/win/firewall.cpp
    src/win/notify.cpp
    src/win/process_map.cpp
  )
  target_link_libraries(gx_core_stub PRIVATE gx_logic gx_store)
endif()

enable_testing()

add_executable(gx_tests
  tests/framework.cpp
  tests/main.cpp
  tests/test_aggregator.cpp
  tests/test_adapter_day.cpp
  tests/test_rule_name.cpp
  tests/test_appearance.cpp
  tests/test_json_field.cpp
  tests/test_transfer_sink.cpp
  tests/test_etw_decode.cpp
  tests/test_file_paths.cpp
  tests/test_limits.cpp
  tests/test_pid_registry.cpp
  tests/test_name_attempt.cpp
  tests/test_local_time.cpp
  tests/test_local_day.cpp
  tests/test_rate_window.cpp
  tests/test_speed_meter.cpp
  tests/test_widget_geometry.cpp
  tests/test_card_text.cpp
  src/win/card_text.cpp
)
target_link_libraries(gx_tests PRIVATE gx_logic)
target_include_directories(gx_tests PRIVATE tests)
add_test(NAME gx_tests COMMAND gx_tests)

add_executable(gx_store_tests tests/framework.cpp tests/main.cpp tests/test_db.cpp
  tests/test_limits_store.cpp)
# The store tests drive the flush the way the meter does, which needs the
# aggregator that feeds it.
target_link_libraries(gx_store_tests PRIVATE gx_store gx_logic)
target_include_directories(gx_store_tests PRIVATE tests)
add_test(NAME gx_store_tests COMMAND gx_store_tests)

add_executable(gx_abi_tests tests/framework.cpp tests/main.cpp tests/test_abi.cpp)
target_include_directories(gx_abi_tests PRIVATE include tests)
if(WIN32)
  target_link_libraries(gx_abi_tests PRIVATE gx_core)
  # The ABI test links the DLL, so it has to sit beside the exe.
  add_custom_command(TARGET gx_abi_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:gx_core> $<TARGET_FILE_DIR:gx_abi_tests>)
else()
  target_link_libraries(gx_abi_tests PRIVATE gx_core_stub)
endif()
add_test(NAME gx_abi_tests COMMAND gx_abi_tests)
