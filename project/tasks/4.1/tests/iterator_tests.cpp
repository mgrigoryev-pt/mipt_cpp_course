// Тесты итератора кольцевого буфера. Занятие 4.1.
//
// До этого занятия итератору хватало трёх операций — `++`, `*` и `!=`:
// столько нужно range-based for. Стандартным алгоритмам нужно больше, и что
// именно, перечислено в постановке. Здесь проверяется, что всё это есть:
// сначала компилятором — концептом std::forward_iterator, — потом запуском
// алгоритмов на буфере, в том числе на буфере, который уже затирал старое.

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string>
#include <utility>

#include "doctest.h"
#include "ring_buffer.h"

using nano_edr::RingBuffer;

namespace {

// Тип итератора берётся у begin(): как он называется внутри буфера,
// тестам знать незачем.
using IntBuffer = RingBuffer<int, 4>;
using IntIterator = decltype(std::declval<const IntBuffer&>().begin());

// Буфер на четыре места, в который положили шесть чисел: 1 и 2 затёрты,
// в логическом порядке лежат 3, 4, 5, 6.
IntBuffer Wrapped() {
    IntBuffer buffer;
    for (int value = 1; value <= 6; ++value) {
        buffer.PushBack(value);
    }
    return buffer;
}

}  // namespace

TEST_CASE("итератор буфера — forward-итератор") {
    // Проверяется компилятором. Если здесь ошибка, итератору не хватает
    // чего-то из таблицы в постановке: псевдонимов типов, operator==,
    // постфиксного ++ или конструктора по умолчанию.
    static_assert(std::forward_iterator<IntIterator>);

    static_assert(std::is_same_v<
                  std::iterator_traits<IntIterator>::value_type, int>);
    static_assert(std::is_same_v<
                  std::iterator_traits<IntIterator>::difference_type,
                  std::ptrdiff_t>);
    static_assert(std::is_base_of_v<
                  std::forward_iterator_tag,
                  std::iterator_traits<IntIterator>::iterator_category>);
    CHECK(true);
}

TEST_CASE("begin и end пустого буфера равны") {
    const IntBuffer buffer;
    CHECK(buffer.begin() == buffer.end());
    CHECK_FALSE(buffer.begin() != buffer.end());
}

TEST_CASE("итераторы сравниваются по положению") {
    const IntBuffer buffer = Wrapped();

    IntIterator first = buffer.begin();
    IntIterator second = buffer.begin();
    CHECK(first == second);

    ++second;
    CHECK(first != second);
    CHECK_FALSE(first == second);

    ++first;
    CHECK(first == second);
}

TEST_CASE("постфиксный ++ возвращает прежнее положение") {
    const IntBuffer buffer = Wrapped();

    IntIterator it = buffer.begin();
    const IntIterator before = it++;

    CHECK(*before == 3);
    CHECK(*it == 4);
}

TEST_CASE("count_if считает по буферу, который затирал старое") {
    const IntBuffer buffer = Wrapped();

    const auto even = std::count_if(buffer.begin(), buffer.end(),
                                    [](int value) { return value % 2 == 0; });
    CHECK(even == 2);  // 4 и 6; затёртая двойка не в счёт

    const auto all = std::count_if(buffer.begin(), buffer.end(),
                                   [](int) { return true; });
    CHECK(all == 4);
}

TEST_CASE("find и distance дают логический индекс") {
    const IntBuffer buffer = Wrapped();

    const IntIterator found = std::find(buffer.begin(), buffer.end(), 5);
    REQUIRE(found != buffer.end());
    CHECK(std::distance(buffer.begin(), found) == 2);
    CHECK(std::distance(buffer.begin(), buffer.end()) == 4);

    // Затёртого значения в буфере нет.
    CHECK(std::find(buffer.begin(), buffer.end(), 1) == buffer.end());
}

TEST_CASE("алгоритмы работают и с буфером строк") {
    RingBuffer<std::string, 3> buffer;
    buffer.PushBack("process_start");
    buffer.PushBack("file_write");
    buffer.PushBack("net_connect");
    buffer.PushBack("file_write");  // затирает process_start

    CHECK(std::count(buffer.begin(), buffer.end(), "file_write") == 2);
    CHECK(std::none_of(buffer.begin(), buffer.end(),
                       [](const std::string& type) {
                           return type == "process_start";
                       }));
    CHECK(std::ranges::any_of(buffer, [](const std::string& type) {
        return type == "net_connect";
    }));
}
