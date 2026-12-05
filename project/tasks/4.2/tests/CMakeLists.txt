# Тесты, выдаваемые на занятии 4.2.
#
# Программа с тестами обёртки над границей и один запуск агента на сценарии
# без журнала. Тесты обёртки трогают границу — им нужен настоящий сценарий,
# путь к нему передаётся сборкой. Подключение — см. постановку занятия.
#
# Правьте этот файл, только если понимаете, зачем: он же прогоняется при сдаче.

# Библиотека с вашим кодом. Цель nano_edr_core создаётся сама, как только
# в src/ появляется хоть один .cpp кроме main.cpp. Если ваша называется иначе,
# передайте имя до подключения: set(NANO_EDR_CORE my_core)
if(NOT DEFINED NANO_EDR_CORE)
    set(NANO_EDR_CORE nano_edr_core)
endif()

if(NOT TARGET ${NANO_EDR_CORE})
    message(FATAL_ERROR
        "Не найдена цель '${NANO_EDR_CORE}' — тестам не с чем линковаться.")
endif()

get_filename_component(NANO_EDR_KIT_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)

add_executable(task4_2_tests
    ${NANO_EDR_KIT_ROOT}/tests/doctest_main.cpp
    ${CMAKE_CURRENT_LIST_DIR}/os_handle_tests.cpp)

target_include_directories(task4_2_tests PRIVATE
    ${NANO_EDR_KIT_ROOT}/tests/third_party)

# Тестам фабрики нужен настоящий журнал: проверяется, что Open отказывает
# на несуществующем файле и не отказывает на исправном.
target_compile_definitions(task4_2_tests PRIVATE
    NANO_EDR_SCENARIOS="${NANO_EDR_KIT_ROOT}/scenarios")

target_link_libraries(task4_2_tests PRIVATE ${NANO_EDR_CORE})

# doctest — сторонний заголовок, предупреждения в нём не ваши.
if(NOT MSVC)
    target_compile_options(task4_2_tests PRIVATE -Wno-old-style-cast)
endif()

add_test(NAME task4_2 COMMAND task4_2_tests)

# ---------------------------------------------------------------------------
# Запуск агента: источник не открылся
# ---------------------------------------------------------------------------
#
# Сценарий, в котором секция [edr] исправна, а журнала событий нет: os_init
# отказывает, и агент обязан сказать об этом и завершиться с кодом 1, а не
# упасть. Сценарий пишется в каталог сборки, чтобы прогон ничего не оставлял
# в проекте.
if(NOT DEFINED NANO_EDR_AGENT)
    if(TARGET nano-edr)
        set(NANO_EDR_AGENT nano-edr)
    else()
        set(NANO_EDR_AGENT nano_edr)
    endif()
endif()

if(TARGET ${NANO_EDR_AGENT})
    set(NANO_EDR_NO_JOURNAL ${CMAKE_CURRENT_BINARY_DIR}/no_journal.cfg)
    file(WRITE ${NANO_EDR_NO_JOURNAL}
        "[sim]\n"
        "events   = no_such_journal.log\n"
        "delivery = inline\n"
        "speed    = instant\n"
        "self_pid = 4242\n"
        "seed     = 1\n"
        "report   = no_journal.report.txt\n"
        "\n"
        "[edr]\n"
        "out = no_journal.detections.txt\n"
        "\n"
        "[agent]\n"
        "quarantine_dir = C:\\quarantine\n")

    add_test(NAME task4_2.no_journal
             COMMAND ${CMAKE_COMMAND}
                     -DEXE=$<TARGET_FILE:${NANO_EDR_AGENT}>
                     -DCODE=1
                     -DARG1=--quiet
                     -DARG2=${NANO_EDR_NO_JOURNAL}
                     -P ${NANO_EDR_KIT_ROOT}/tasks/3.3/tests/run_agent.cmake)
    set_tests_properties(task4_2.no_journal PROPERTIES TIMEOUT 60)
endif()
