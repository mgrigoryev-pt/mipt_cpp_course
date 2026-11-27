// Тесты пределов модели сущностей. Занятие 4.1.
//
// Проверять Evict надо не «работает ли», а «что именно удаляется»: Evict,
// который удаляет не то, хуже отсутствующего, потому что выглядит как
// работающий. Поэтому каждый случай называет записи, которые обязаны
// остаться, и записи, которых быть не должно.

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
// Evict: пределы по возрасту и по объёму
// ---------------------------------------------------------------------------

TEST_CASE("без пределов Evict не удаляет ничего") {
    EntityModel model;
    model.SetLimits(NoEviction());

    model.Observe(Start("1042", "880", "cmd.exe", 1000));
    model.Observe(Write("1042", "C:\\Temp\\a.js", 2000));
    model.Observe(Make("process_start", "1101", 9000000,
                       {Field{"ppid", "1042"}, Field{"image", "x.exe"}}));
    model.Evict();

    CHECK(model.eviction().total() == 0);
    CHECK(model.FindProcess("1042") != nullptr);
    CHECK(model.FindFile("C:\\Temp\\a.js") != nullptr);
}

TEST_CASE("по возрасту удаляется то, что давно не встречалось") {
    EntityModel model;
    EvictionLimits limits = NoEviction();
    limits.max_idle_ms = 5000;
    model.SetLimits(limits);

    model.Observe(Start("1042", "880", "cmd.exe", 1000));
    model.Observe(Write("1042", "C:\\Temp\\old.js", 1000));
    model.Observe(Start("1101", "880", "wscript.exe", 20000));
    model.Observe(Write("1101", "C:\\Temp\\fresh.js", 20000));

    CHECK(model.last_seen().ms == 20000);
    model.Evict();

    // 1042 не встречался девятнадцать секунд, 1101 встретился только что.
    CHECK(model.FindProcess("1042") == nullptr);
    CHECK(model.FindProcess("1101") != nullptr);
    CHECK(model.FindFile("C:\\Temp\\old.js") == nullptr);
    CHECK(model.FindFile("C:\\Temp\\fresh.js") != nullptr);

    CHECK(model.eviction().processes == 1);
    CHECK(model.eviction().files == 1);
    CHECK(model.eviction().total() == 2);
}

TEST_CASE("запись ровно на границе возраста остаётся") {
    // Удаляется то, что старше предела: строго больше, а не «больше или равно».
    EntityModel model;
    EvictionLimits limits = NoEviction();
    limits.max_idle_ms = 5000;
    model.SetLimits(limits);

    model.Observe(Start("1042", "880", "cmd.exe", 1000));
    model.Observe(Start("1101", "880", "wscript.exe", 6000));
    model.Evict();

    CHECK(model.FindProcess("1042") != nullptr);
    CHECK(model.eviction().total() == 0);
}

TEST_CASE("любое событие с номером обновляет возраст записи") {
    // Возраст считается от последнего события с этим номером, а не от старта.
    // Процесс, запущенный час назад и работающий сейчас, свежий.
    EntityModel model;
    EvictionLimits limits = NoEviction();
    limits.max_idle_ms = 5000;
    model.SetLimits(limits);

    model.Observe(Start("1042", "880", "cmd.exe", 1000));
    model.Observe(Write("1042", "C:\\Temp\\a.js", 19000));
    model.Observe(Start("1101", "880", "wscript.exe", 20000));
    model.Evict();

    CHECK(model.FindProcess("1042") != nullptr);
    CHECK(model.eviction().processes == 0);
}

TEST_CASE("по объёму удаляются самые давние") {
    EntityModel model;
    EvictionLimits limits = NoEviction();
    limits.max_processes = 2;
    model.SetLimits(limits);

    // Номера идут против времени: удалять надо по last_seen, а не по номеру.
    model.Observe(Start("400", "4", "a.exe", 1000));
    model.Observe(Start("300", "4", "b.exe", 2000));
    model.Observe(Start("200", "4", "c.exe", 3000));
    model.Observe(Start("100", "4", "d.exe", 4000));
    model.Evict();

    CHECK(model.process_count() == 2);
    CHECK(model.FindProcess("400") == nullptr);
    CHECK(model.FindProcess("300") == nullptr);
    CHECK(model.FindProcess("200") != nullptr);
    CHECK(model.FindProcess("100") != nullptr);
    CHECK(model.eviction().processes == 2);
}

TEST_CASE("предел по объёму соблюдается и при выключенном возрасте") {
    // Возраст и объём решают разные задачи, и вторая обязана работать сама.
    // Лекция 13 про это прямым текстом: гарантию даёт только жёсткий предел.
    EntityModel model;
    EvictionLimits limits;
    limits.max_files = 3;
    limits.max_idle_ms = 0;
    model.SetLimits(limits);

    for (std::uint64_t i = 0; i < 10; ++i) {
        model.Observe(Write("1042", "C:\\Temp\\f" + std::to_string(i) + ".dat",
                            1000 + i));
    }
    model.Evict();

    CHECK(model.file_count() == 3);
    CHECK(model.FindFile("C:\\Temp\\f9.dat") != nullptr);
    CHECK(model.FindFile("C:\\Temp\\f7.dat") != nullptr);
    CHECK(model.FindFile("C:\\Temp\\f6.dat") == nullptr);
    CHECK(model.FindFile("C:\\Temp\\f0.dat") == nullptr);
    CHECK(model.eviction().files == 7);
}

TEST_CASE("при равном времени первой удаляется запись с меньшим ключом") {
    // Ничья по last_seen. Без названного правила результат зависел бы
    // от порядка обхода словаря, то есть от реализации библиотеки.
    EntityModel model;
    EvictionLimits limits = NoEviction();
    limits.max_files = 2;
    model.SetLimits(limits);

    model.Observe(Write("1042", "C:\\Temp\\c.dat", 1000));
    model.Observe(Write("1042", "C:\\Temp\\a.dat", 1000));
    model.Observe(Write("1042", "C:\\Temp\\b.dat", 1000));
    model.Evict();

    CHECK(model.file_count() == 2);
    CHECK(model.FindFile("C:\\Temp\\a.dat") == nullptr);
    CHECK(model.FindFile("C:\\Temp\\b.dat") != nullptr);
    CHECK(model.FindFile("C:\\Temp\\c.dat") != nullptr);
}

TEST_CASE("удалённый процесс не находится ни одним запросом") {
    EntityModel model;
    EvictionLimits limits = NoEviction();
    limits.max_idle_ms = 1000;
    model.SetLimits(limits);

    model.Observe(Start("1042", "880", "cmd.exe", 1000));
    model.Observe(Start("1101", "880", "wscript.exe", 50000));
    model.Evict();

    CHECK(model.FindProcess("1042") == nullptr);
    CHECK(model.GetAncestorChain("1042").empty());
    CHECK(model.GetProcessTree("1042").empty());
    CHECK(model.DescribeChain("1042").empty());
}

TEST_CASE("цепочка обрывается на удалённом предке") {
    // Настоящая цена предела, и её надо знать: агент с ограниченной
    // памятью отвечает на вопросы про связи хуже, чем агент без предела.
    // Выбор здесь не между «точно» и «неточно», а между «неточно»
    // и «съел память хоста».
    EntityModel model;
    EvictionLimits limits = NoEviction();
    limits.max_processes = 1;
    model.SetLimits(limits);

    model.Observe(Start("1042", "880", "cmd.exe", 1000));
    model.Observe(Start("1101", "1042", "wscript.exe", 2000));
    model.Evict();

    const std::vector<std::string> chain = model.GetAncestorChain("1101");
    REQUIRE(chain.size() == 1);
    CHECK(chain[0] == "1101");
}
