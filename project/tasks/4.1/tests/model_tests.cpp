// Тесты модели сущностей на словарях. Занятие 4.1.
//
// Два предмета проверки.
//
// Первый — модель после замены векторов словарями отвечает то же, что раньше.
// Это проверяют и тесты занятия 3.2, они по-прежнему подключены; здесь два
// случая: повторный старт номера и поле last_seen.
//
// Второй — порядок. Обход словаря порядка не имеет, а три функции модели
// отдают результат наружу, и порядок у них задан в entity_model.h.
//
// Метод Evict проверяет отдельная программа — evict_tests.cpp.

#include <cstdint>
#include <string>
#include <vector>

#include "doctest.h"
#include "entity_model.h"
#include "event.h"

using nano_edr::EntityModel;
using nano_edr::Event;
using nano_edr::EventParts;
using nano_edr::EvictionLimits;
using nano_edr::Field;
using nano_edr::FileRecord;
using nano_edr::ProcessRecord;
using nano_edr::Timestamp;

namespace {

Event Make(const std::string& type, const std::string& pid,
           std::uint64_t ts_ms, const std::vector<Field>& fields) {
    EventParts parts;
    parts.ts = std::to_string(ts_ms);
    parts.type = type;
    parts.pid = pid;
    parts.fields = fields;
    return Event(parts);
}

Event Start(const std::string& pid, const std::string& ppid,
            const std::string& image, std::uint64_t ts_ms) {
    return Make("process_start", pid, ts_ms,
                {Field{"ppid", ppid}, Field{"image", image}});
}

Event Write(const std::string& pid, const std::string& path,
            std::uint64_t ts_ms) {
    return Make("file_write", pid, ts_ms,
                {Field{"path", path}, Field{"size", "1024"}});
}

// Пределы, при которых Evict не удаляет ничего: так проверяется всё, что
// не про него.
EvictionLimits NoEviction() {
    EvictionLimits limits;
    limits.max_processes = 100000;
    limits.max_files = 100000;
    limits.max_idle_ms = 0;
    return limits;
}

}  // namespace

// ---------------------------------------------------------------------------
// Словарь по номеру
// ---------------------------------------------------------------------------

TEST_CASE("повторный старт номера перезаписывает запись") {
    // Ключ записи — номер. Второй process_start с тем же номером не заводит
    // вторую запись, а обновляет первую: так было на векторе, так и осталось.
    EntityModel model;
    model.SetLimits(NoEviction());

    model.Observe(Start("1042", "880", "wscript.exe", 1000));
    model.Observe(Make("process_end", "1042", 1800, {Field{"exit", "0"}}));
    model.Observe(Start("1042", "900", "notepad.exe", 2000));

    CHECK(model.process_count() == 1);

    const ProcessRecord* current = model.FindProcess("1042");
    REQUIRE(current != nullptr);
    CHECK(current->image == "notepad.exe");
    CHECK(current->ppid == "900");
    CHECK(current->start.ms == 2000);
    CHECK(current->alive);
}

TEST_CASE("запись помнит время последнего события о ней") {
    EntityModel model;
    model.SetLimits(NoEviction());

    model.Observe(Start("1042", "880", "cmd.exe", 1000));
    model.Observe(Write("1042", "C:\\Temp\\a.js", 3000));
    model.Observe(Start("1101", "1042", "wscript.exe", 5000));

    CHECK(model.last_seen().ms == 5000);

    const ProcessRecord* writer = model.FindProcess("1042");
    REQUIRE(writer != nullptr);
    // Запись в файл — событие с номером 1042, оно и было последним о нём.
    // Старт ребёнка номер 1042 называет только в поле ppid, и это не в счёт.
    CHECK(writer->last_seen.ms == 3000);

    const FileRecord* file = model.FindFile("C:\\Temp\\a.js");
    REQUIRE(file != nullptr);
    CHECK(file->last_seen.ms == 3000);
}

// ---------------------------------------------------------------------------
// Порядок, которого у словаря нет
// ---------------------------------------------------------------------------

TEST_CASE("поддерево упорядочено по времени старта") {
    // Порядок обхода хеш-таблицы стандарт не определяет, а из порядка
    // поддерева получается порядок действий в плане реагирования. Значит
    // порядок здесь обязан быть задан, а не унаследован от реализации.
    EntityModel model;
    model.SetLimits(NoEviction());

    // Номера нарочно идут против времени: сортировка по номеру вместо
    // времени старта дала бы обратный порядок.
    model.Observe(Start("500", "4", "svchost.exe", 900));
    model.Observe(Start("120", "500", "third.exe", 3000));
    model.Observe(Start("9000", "500", "first.exe", 1000));
    model.Observe(Start("7000", "500", "second.exe", 2000));

    const std::vector<std::string> tree = model.GetProcessTree("500");
    REQUIRE(tree.size() == 4);
    CHECK(tree[0] == "500");
    CHECK(tree[1] == "9000");
    CHECK(tree[2] == "7000");
    CHECK(tree[3] == "120");
}

TEST_CASE("дети идут раньше внуков, при равном старте — по номеру") {
    EntityModel model;
    model.SetLimits(NoEviction());

    model.Observe(Start("500", "4", "svchost.exe", 900));
    model.Observe(Start("700", "500", "b.exe", 2000));
    model.Observe(Start("600", "500", "a.exe", 2000));
    // Внук стартовал раньше второго ребёнка, но стоит после обоих детей.
    model.Observe(Start("650", "600", "c.exe", 1500));

    const std::vector<std::string> tree = model.GetProcessTree("500");
    REQUIRE(tree.size() == 4);
    CHECK(tree[0] == "500");
    CHECK(tree[1] == "600");
    CHECK(tree[2] == "700");
    CHECK(tree[3] == "650");
}

TEST_CASE("файлы процесса упорядочены по пути") {
    EntityModel model;
    model.SetLimits(NoEviction());

    model.Observe(Make("file_create", "1042", 1000,
                       {Field{"path", "C:\\Temp\\z.js"}}));
    model.Observe(Make("file_create", "1042", 1100,
                       {Field{"path", "C:\\Temp\\a.js"}}));
    model.Observe(Make("file_create", "1042", 1200,
                       {Field{"path", "C:\\Temp\\m.js"}}));

    const std::vector<std::string> files = model.GetFilesCreatedBy("1042");
    REQUIRE(files.size() == 3);
    CHECK(files[0] == "C:\\Temp\\a.js");
    CHECK(files[1] == "C:\\Temp\\m.js");
    CHECK(files[2] == "C:\\Temp\\z.js");
}

TEST_CASE("при равном времени записи связка выбирает меньший путь") {
    // Ничья по времени. До 4.1 её разрешал порядок появления в векторе,
    // то есть порядок событий; теперь порядка обхода нет вообще, и правило
    // приходится назвать.
    EntityModel model;
    model.SetLimits(NoEviction());

    // Шесть файлов с одним временем записи, и все названы в командной строке.
    // Решение без правила ничьей вернёт тот, что попался при обходе словаря
    // первым или последним, — и угадает меньший путь в одном случае из шести.
    std::string cmdline = "wscript.exe";
    for (const char* name : {"d", "b", "f", "a", "e", "c"}) {
        const std::string path = std::string("C:\\Temp\\") + name + ".js";
        model.Observe(Write("1042", path, 1000));
        cmdline += " " + path;
    }
    model.Observe(Make("process_start", "1101", 1500,
                       {Field{"ppid", "1042"},
                        Field{"image", "C:\\Windows\\wscript.exe"},
                        Field{"cmdline", cmdline}}));

    const FileRecord* source = model.FindSpawnSource("1101");
    REQUIRE(source != nullptr);
    CHECK(source->path == "C:\\Temp\\a.js");
}
