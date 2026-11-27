# Тесты, выдаваемые на занятии 4.1.
#
# Пять программ, по одной на предмет: итератор кольцевого буфера, ключ
# подавления дубликатов, модель сущностей на словарях, пределы модели
# и правила с состоянием. Программ пять, а не одна, чтобы каждую можно было
# собрать и запустить, как только готов её шаг постановки: одна программа
# не слинковалась бы, пока не написано всё занятие.
#
# Ни один из тестов не трогает ни границу, ни диск — проверяются структуры
# данных и то, что из них следует. Подключение — см. постановку занятия.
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

# Точка входа doctest компилируется один раз на все пять программ.
add_library(task4_1_doctest_main OBJECT
    ${NANO_EDR_KIT_ROOT}/tests/doctest_main.cpp)

target_include_directories(task4_1_doctest_main PRIVATE
    ${NANO_EDR_KIT_ROOT}/tests/third_party)

# doctest — сторонний заголовок, предупреждения в нём не ваши.
if(NOT MSVC)
    target_compile_options(task4_1_doctest_main PRIVATE -Wno-old-style-cast)
endif()

#   nano_edr_task4_1(<имя> <файл> [HEADERS_ONLY])
#
# Программа task4_1_<имя>_tests и тест task4_1.<имя>.
#
# HEADERS_ONLY — тесту нужны только ваши заголовки, без библиотеки: у неё
# берутся каталоги заголовков, а сама она не линкуется и не собирается. Такая
# программа собирается, даже пока в src/ есть файл с ошибкой компиляции.
function(nano_edr_task4_1 name file)
    cmake_parse_arguments(PARSE_ARGV 2 arg "HEADERS_ONLY" "" "")
    set(target task4_1_${name}_tests)

    add_executable(${target}
        $<TARGET_OBJECTS:task4_1_doctest_main>
        ${CMAKE_CURRENT_LIST_DIR}/${file})

    target_include_directories(${target} PRIVATE
        ${NANO_EDR_KIT_ROOT}/tests/third_party)

    if(arg_HEADERS_ONLY)
        target_include_directories(${target} PRIVATE
            $<TARGET_PROPERTY:${NANO_EDR_CORE},INTERFACE_INCLUDE_DIRECTORIES>
            ${NANO_EDR_KIT_ROOT}/include)
    else()
        target_link_libraries(${target} PRIVATE ${NANO_EDR_CORE})
    endif()

    if(NOT MSVC)
        target_compile_options(${target} PRIVATE -Wno-old-style-cast)
    endif()

    add_test(NAME task4_1.${name} COMMAND ${target})
endfunction()

nano_edr_task4_1(iterator iterator_tests.cpp HEADERS_ONLY)
nano_edr_task4_1(key      dedup_key_tests.cpp HEADERS_ONLY)
nano_edr_task4_1(model    model_tests.cpp)
nano_edr_task4_1(evict    evict_tests.cpp)
nano_edr_task4_1(tick     tick_tests.cpp)
