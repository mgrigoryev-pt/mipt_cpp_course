// Тесты ключа подавления дубликатов. Занятие 4.1.
//
// DedupSink с занятия 3.2 искал пару «правило + процесс» перебором вектора.
// На этом занятии пара становится ключом словаря — структурой DedupKey
// в вашем `src/dedup_sink.h`, — а словарю для своего ключа нужны сравнение
// и специализация std::hash.
//
// Само подавление проверяют семь случаев набора 3.2: они по-прежнему
// подключены и обязаны остаться зелёными после замены вектора словарём.

#include <cstddef>
#include <functional>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>

#include "dedup_sink.h"
#include "doctest.h"

using nano_edr::DedupKey;

TEST_CASE("хеш ключа не бросает") {
    // Требование стандарта, а не пожелание: unordered_map зовёт хеш в местах,
    // где раскрутка стека оставила бы таблицу в половинчатом состоянии.
    // Проверяется компилятором, а не запуском, — потому и static_assert.
    static_assert(std::is_nothrow_invocable_r_v<std::size_t,
                                                std::hash<DedupKey>,
                                                const DedupKey&>);
    CHECK(true);
}

TEST_CASE("ключи сравниваются по обоим полям") {
    const DedupKey first{"ransom_extension", "2210"};
    const DedupKey same{"ransom_extension", "2210"};
    const DedupKey other_pid{"ransom_extension", "2211"};
    const DedupKey other_rule{"hidden_powershell", "2210"};

    CHECK(first == same);
    CHECK_FALSE(first == other_pid);
    CHECK_FALSE(first == other_rule);
}

TEST_CASE("равные ключи дают равный хеш") {
    const DedupKey first{"ransom_extension", "2210"};
    const DedupKey same{"ransom_extension", "2210"};

    const std::hash<DedupKey> hash;
    // Равные ключи обязаны давать равный хеш — это контракт. Обратное
    // не обязано выполняться, и проверять «разные ключи дают разный хеш»
    // было бы проверкой отсутствия коллизий, то есть неверной проверкой.
    CHECK(hash(first) == hash(same));
}

TEST_CASE("хеш зависит от обоих полей") {
    // Не про коллизии вообще, а про одну конкретную ошибку: хеш, который
    // смотрит только на одно поле, складывает все ключи одного правила
    // (или одного процесса) в одну корзину. Двадцать разных значений поля
    // дадут один и тот же хеш только у такого хеша.
    const std::hash<DedupKey> hash;

    std::unordered_set<std::size_t> by_pid;
    std::unordered_set<std::size_t> by_rule;
    for (int i = 0; i < 20; ++i) {
        by_pid.insert(hash(DedupKey{"rule", std::to_string(1000 + i)}));
        by_rule.insert(hash(DedupKey{"rule_" + std::to_string(i), "1042"}));
    }
    CHECK(by_pid.size() > 1);
    CHECK(by_rule.size() > 1);
}

TEST_CASE("ключ годится словарю") {
    std::unordered_map<DedupKey, int> seen;
    seen[DedupKey{"a", "1"}] = 1;
    seen[DedupKey{"a", "2"}] = 2;
    seen[DedupKey{"b", "1"}] = 3;
    seen[DedupKey{"a", "1"}] = 4;  // тот же ключ, что первый

    CHECK(seen.size() == 3);
    CHECK(seen.at(DedupKey{"a", "1"}) == 4);
    CHECK(seen.contains(DedupKey{"b", "1"}));
    CHECK_FALSE(seen.contains(DedupKey{"b", "2"}));
}
