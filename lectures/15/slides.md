---
marp: true
theme: pt
footer: 'Программирование на языке C++. ВШПИ МФТИ 2026'
paginate: true
---
<style>
section {
    font-size: 25px;
}
</style>

<!-- _class: lead -->

# Лекция 15.

## Повторение: темы, которые выбрала группа

---

# План

1. Что выбрала группа
2. `const` и `static`
3. Linkage и пространства имён
4. Раскрутка стека и время жизни
5. Исключения в колбэке C-библиотеки
6. Множественное наследование: сдвиг указателя
7. Виртуальные функции: кто выбирает вызов
8. Идеальная передача
9. Утилитарные типы и время жизни данных
10. Как устроен `optional`
11. Алгоритмы и их предусловия
12. Экзамен

---
<!-- header: 1. Что выбрала группа -->

# 1. Что выбрала группа

| Тема | Голосов | Раздел |
|---|---|---|
| Утилитарные типы (vocabulary types), алгоритмы, `const` и `static` | 10 (50%) | 2, 9, 11 |
| Исключения, время жизни (lifetime) объекта в колбэке (callback) C-библиотеки, раскрутка стека (stack unwinding) | 10 (50%) | 4, 5 |
| Идеальная передача (perfect forwarding) | 8 (40%) | 8 |
| ООП, виртуальные функции (virtual functions) | 6 (30%) | 7 |
| `namespace`, `using`, безымянное пространство имён (unnamed namespace) и linkage | 5 (25%) | 3 |
| Устройство `optional` | 4 (20%) | 10 |
| Layout при множественном наследовании (multiple inheritance) и сдвиг указателя при upcast | 3 (15%) | 6 |

---

## Как устроена лекция

- **Порядок — по курсу, а не по голосам.** Темы опираются друг на друга: идеальная передача пригодится в устройстве `optional`, исключения — в колбэке C
- **Пересказ под другим углом**, а не повтор слайдов: те же механизмы, но через вопрос «что здесь решает компилятор, а что — программа»
- **В каждом разделе задача в формате экзамена:** предсказать вывод, найти ошибку, исправить. Код до 15 строк, как в билетах
- Ответ — на следующем слайде. Сначала попробуйте сами

Всё, что выходит за лекции 1–14, помечено: на экзамен это не выносится.

---
<!-- header: 2. const и static -->

# 2. `const` и `static`

## `const` до звёздочки и после неё

| Запись | Что менять нельзя |
|---|---|
| `const int x` | `x` |
| `const int* p` — то же, что `int const* p` | `*p`: то, на что указывает `p` |
| `int* const p` | `p`: сам указатель |
| `const int* const p` | ни то, ни другое |
| `void f(const Event& e)` | `e` внутри `f` |
| `int size() const` | поля `*this` внутри метода |

**Правило:** `const` до `*` запрещает менять то, на что указывают; `const` после `*` — сам указатель. Объявление читается справа налево: `int* const p` — «`p` — константный указатель на `int`».

---

## Задача: какие строки не скомпилируются

```cpp
int a = 1;
int b = 2;
const int* p = &a;
int* const q = &a;

p = &b;    // 1
*p = 5;    // 2
q = &b;    // 3
*q = 5;    // 4
```

---

## Ответ

Не компилируются строки 2 и 3:

```
error: assignment of read-only location '* p'
error: assignment of read-only variable 'q'
```

- `p` — указатель **на константу**: переставить его можно (1), писать через него нельзя (2)
- `q` — **константный указатель**: писать через него можно (4), переставить нельзя (3)

`const int*` не делает `a` константой: та же `a` меняется через `q`. Он обещает только, что **через этот указатель** её не поменяют.

---

## `const`-метод — часть интерфейса

```cpp
class Allowlist {
public:
    std::size_t size() const { return names_.size(); }
    const std::string& operator[](std::size_t i) const { return names_[i]; }
    std::string& operator[](std::size_t i) { return names_[i]; }

private:
    std::vector<std::string> names_{};
};

void print_all(const Allowlist& list);   // внутри — только const-методы
```

**Подвох:** метод только читает, но `const` у него забыт — и объект, пришедший по `const&`, его не вызовет. Ошибка всплывёт не в классе, а у первого, кто передал его по константной ссылке.

---

## `static`: одно слово, три смысла

```cpp
static int g_seen{};        // у глобального имени: видно только в этом .cpp

int next_id() {
    static int id{};        // у локальной: живёт до конца программы
    return ++id;
}

class Rule {
public:
    Rule() { ++created; }
    static int created;     // у члена класса: одно поле на все объекты
};

int Rule::created = 0;
```

Три вопроса — три смысла: **кому видно** (linkage), **сколько живёт** (storage duration), **сколько копий** (одна на класс).

---

## Задача: что напечатает

```cpp
int x = next_id();
int y = next_id();
int z = next_id();
std::print("{} {} {}\n", x, y, z);

Rule r1;
Rule r2;
std::print("{}\n", Rule::created);
```

Функции и класс — с предыдущего слайда.

---

## Ответ

```
1 2 3
2
```

- `id` создаётся **при первом проходе** через объявление, дальше сохраняет значение между вызовами
- `created` — одно поле на класс: оба конструктора увеличили одну и ту же переменную

Вызовы `next_id()` разнесены по строкам намеренно. В `std::print("{} {} {}", next_id(), next_id(), next_id())` порядок вычисления аргументов не задан, и вывод может оказаться `3 2 1`.

---
<!-- header: 3. Linkage и пространства имён -->

# 3. Linkage и пространства имён

Каждый `.cpp` компилируется **отдельно** — это единица трансляции (translation unit). Линкер (linker) потом склеивает объектные файлы по именам.

- **External linkage** — имя попадает в общую таблицу и видно из других единиц трансляции. Так по умолчанию у функций и глобальных переменных
- **Internal linkage** — имя остаётся внутри своей единицы трансляции. Так у `static`, у всего в безымянном пространстве имён (unnamed namespace) и у `const` на уровне файла

Подробно модель сборки разобрана в дополнительном материале `extra/build-model/`.

---

## Задача: что скажет сборка

```cpp
// a.cpp
int counter = 0;
int bump_b();

int main() {
    ++counter;
    std::print("{} {}\n", counter, bump_b());
}
```

```cpp
// b.cpp
int counter = 0;
int bump_b() { return ++counter; }
```

`g++ a.cpp b.cpp`

---

## Ответ

Компиляция проходит, ломается **линковка**: `multiple definition of 'counter'`. У обеих `counter` external linkage — два символа с одним именем. Исправление зависит от замысла:

| Замысел | Как |
|---|---|
| у `b.cpp` своя переменная | `namespace { int counter = 0; }` или `static int counter = 0;` |
| переменная одна на программу | `extern int counter;` в заголовке, определение — в одном `.cpp` |
| одна, и определение в заголовке | `inline int counter = 0;` (C++17) |

С безымянным пространством имён вывод — `1 1`: у каждого файла свой счётчик.

---

## Безымянное пространство имён вместо `static`

`static` прячет переменные и функции, но не типы:

```cpp
struct Entry { int pid{}; };                       // a.cpp
struct Entry { std::string path{}; int pid{}; };   // b.cpp
```

Нарушение ODR (one definition rule): одно имя, два определения. Ни компилятор, ни линкер не обязаны это заметить — **UB без диагностики**.

```cpp
namespace {
struct Entry { int pid{}; };   // у каждого .cpp свой Entry
}  // namespace
```

**Привычка профессионального C++:** всё, что нужно только этому `.cpp`, — в безымянное пространство имён.

---

## Что можно писать в заголовке

| В заголовке | Что будет |
|---|---|
| `const int kMaxRules = 64;` | ok: internal linkage, у каждого `.cpp` своя копия |
| `int g_limit = 64;` | `multiple definition`, как только заголовок включат два `.cpp` |
| `inline int g_limit = 64;` | ok: одна переменная на программу |
| `using RuleId = std::uint32_t;` | ok: псевдоним, а не объект |
| `using namespace std;` | компилируется, но вываливает `std` в каждый файл, который включит заголовок |

`using namespace` в своём `.cpp` — дело этого файла. В заголовке — решение за всех, кто его включает, и отменить его они не могут.

---
<!-- header: 4. Раскрутка стека и время жизни -->

# 4. Раскрутка стека и время жизни

Между `throw` и `catch` программа не прыгает: она выходит из каждого кадра по очереди и разрушает его локальные объекты. Это раскрутка стека (stack unwinding).

![width:900px](../03/img/throw-path.svg)

---

## Задача: что напечатает

```cpp
struct Tracer {
    explicit Tracer(const char* name) : name_{name} { std::print("+{} ", name_); }
    ~Tracer() { std::print("-{} ", name_); }
    const char* name_{};
};

void parse() { Tracer t{"parse"}; throw std::runtime_error("bad line"); }

void load() {
    Tracer t{"load"};
    parse();
    Tracer never{"never"};
}

int main() {
    try { Tracer m{"try"}; load(); }
    catch (const std::exception& e) { std::print("catch: {}\n", e.what()); }
}
```

---

## Ответ

```
+try +load +parse -parse -load -try catch: bad line
```

- Деструкторы зовутся **в обратном порядке** — от кадра, где бросили, наружу
- `never` не печатается ни разу: до его объявления управление не дошло, а разрушается только то, что было создано
- `-try` стоит **до** `catch`: блок `try` закрывается раньше, чем начинает работать обработчик, и `m` к этому моменту уже нет

---

## Задача: исключение из конструктора

```cpp
class Agent {
public:
    Agent() : log_{"log"}, queue_{"queue"} {
        std::print("body ");
        throw std::runtime_error("no config");
    }
    ~Agent() { std::print("~Agent "); }

private:
    Tracer log_;
    Tracer queue_;
};

int main() {
    try { Agent a; }
    catch (const std::exception& e) { std::print("catch: {}\n", e.what()); }
}
```

---

## Ответ

```
+log +queue body -queue -log catch: no config
```

- Поля, которые **успели** создаться, разрушаются в обратном порядке
- `~Agent` **не вызывается**: объект не был создан, а деструктор есть только у созданного объекта

Отсюда правило лекции 4 в другом свете. Если конструктор взял ресурс голым `new`, а потом бросил — ресурс потерян: удалить его мог бы только `~Agent`. Если ресурс лежит в поле `std::unique_ptr`, его освободит деструктор поля.

**Правило:** всё, что конструктор захватывает, сразу отдаётся во владение (ownership) полю.

---

## Когда раскрутки не будет

| Ситуация | Что происходит |
|---|---|
| Исключение вышло из `noexcept`-функции | `std::terminate`, без раскрутки |
| Деструктор бросил во время раскрутки | `std::terminate`: деструкторы `noexcept` по умолчанию |
| Исключение не поймал никто | `std::terminate`; раскрутят ли стек до этого — implementation-defined |
| Исключение вылетело в кадр кода на C | UB: раскручивать такой кадр нечем — раздел 5 |

Первые три — честное аварийное завершение. Последнее — нет.

---
<!-- header: 5. Исключения в колбэке C-библиотеки -->

# 5. Исключения в колбэке C-библиотеки

Библиотека, на которую подписываемся:

```cpp
struct lib_event { int pid; const char* name; };

// 0 — разбирать дальше, не 0 — остановить разбор
using lib_callback = int (*)(const lib_event* e, void* ctx);

void lib_subscribe(lib_callback cb, void* ctx);   // запомнить cb и ctx
void lib_unsubscribe(void* ctx);                  // забыть подписку
int lib_poll();   // разобрать события: на каждое cb(&e, ctx);
                  // не 0 — колбэк остановил разбор
```

Трамплин (trampoline) — статическая функция ровно такой сигнатуры (signature): приводит `ctx` обратно к объекту и зовёт метод. В лекции 10 колбэк ничего не возвращал; здесь он умеет остановить разбор, и это понадобится для ошибок.

---

## Подписчик: программа целиком

```cpp
class Collector {
public:
    void subscribe() { lib_subscribe(&trampoline, this); }

private:
    static int trampoline(const lib_event* e, void* ctx) {
        static_cast<Collector*>(ctx)->on_event(*e);
        return 0;
    }
    void on_event(const lib_event& e) {
        std::print("{} {}\n", e.pid, e.name);
    }
};

int main() {
    Collector collector;
    collector.subscribe();
    lib_poll();   // библиотека отдаёт события, на каждое — трамплин
}
```

---

## Как идут вызовы

![width:820px](../10/img/trampoline-calls.svg)

---

## Задача: что сломано в каждом варианте программы

```cpp
// Вариант 1
void start_monitoring() {
    Collector collector;
    collector.subscribe();
}
int main() { start_monitoring(); lib_poll(); }

// Вариант 2: другое тело on_event
void Collector::on_event(const lib_event& e) {
    if (e.pid == 0) { throw std::invalid_argument("pid 0"); }
    std::print("{} {}\n", e.pid, e.name);
}

// Вариант 3
int main() {
    std::vector<Collector> collectors(4);
    for (auto& c : collectors) { c.subscribe(); }
    collectors.emplace_back();
    lib_poll();
}
```

---

## Ответ

1. **`collector` умирает раньше подписки.** Когда `main` зовёт `lib_poll`, `start_monitoring` уже вернулась, а в `ctx` остался адрес мёртвого объекта. Колбэк — обращение к нему, UB
2. **Исключение из `on_event` вылетает в кадр `lib_poll`.** Код на C раскручивать не умеет — UB. Трамплин обязан быть `noexcept` и ловить всё
3. **`emplace_back` переносит объекты.** Вектор вырос, буфер переехал, а у библиотеки остались четыре старых адреса

У первого и третьего вариантов причина одна: объект обязан жить, пока действует подписка, и не менять адреса.

---

## Подписка — это ресурс

```cpp
class Collector {
public:
    Collector() { lib_subscribe(&trampoline, this); }
    ~Collector() { lib_unsubscribe(this); }

    Collector(const Collector&) = delete;
    Collector& operator=(const Collector&) = delete;
    // ...
};
```

- Подписка взята в конструкторе, снята в деструкторе — RAII, как с памятью
- Копирование запрещено, и тем самым запрещено перемещение: объявленный копирующий конструктор (copy constructor) отменяет неявный move-конструктор (move constructor). Объект не может оказаться по другому адресу
- Хранить такие объекты в векторе — через `std::unique_ptr<Collector>`: переезжают указатели, а не сами объекты

---

## Как донести ошибку до C++-стороны

```cpp
static int trampoline(const lib_event* e, void* ctx) noexcept {
    auto* self = static_cast<Collector*>(ctx);
    try {
        self->on_event(*e);
        return 0;                                    // разбирать дальше
    } catch (...) {
        self->failure_ = std::current_exception();   // запомнить
        return 1;                                    // остановить разбор
    }
}
void poll() {
    if (lib_poll() != 0) {                           // граница C позади
        std::rethrow_exception(failure_);            // бросить снова
    }
}
```

Разбор останавливается на первой ошибке, и наружу уходит она, а не последняя. `failure_` — поле типа `std::exception_ptr`: его в лекциях не было, на экзамен он не выносится.

---

## Путь исключения

![width:900px](img/c-boundary.svg)

---
<!-- header: 6. Множественное наследование -->

# 6. Множественное наследование: сдвиг указателя

Базы лежат в объекте подряд, в порядке объявления, и в начале объекта — только первая.

![width:900px](../06/img/multiple-layout.svg)

Upcast ко второй базе — не смена типа, а **сдвиг адреса** на её смещение внутри объекта. Компилятор делает его сам: он знает оба типа.

---

## Задача: что напечатает

```cpp
struct Reader { int fd_in{}; };
struct Writer { int fd_out{}; };
struct Pipe : Reader, Writer { int flags{}; };

Pipe p;
Reader* r = &p;
Writer* w = &p;
void* raw = &p;

std::print("{}\n", static_cast<void*>(r) == raw);     // 1
std::print("{}\n", static_cast<void*>(w) == raw);     // 2
std::print("{}\n", w == &p);                          // 3
std::print("{}\n", static_cast<Writer*>(raw) == w);   // 4
```

---

## Ответ

`true`, `false`, `true`, `false`

| Строка | Почему |
|---|---|
| 1 | `Reader` — первая база, лежит в начале `Pipe` |
| 2 | `Writer` лежит после `Reader`, на 4 байта дальше |
| 3 | перед сравнением `&p` приводится к `Writer*` — с тем же сдвигом |
| 4 | из `void*` не видно, что там `Pipe`: сдвига нет, получился адрес `Reader` |

**Подвох:** та же ловушка в колбэке C из раздела 5. Положили в `ctx` один тип, а в трамплине привели к другому — адрес не тот, UB. Из `void*` приводят ровно к тому типу, который туда положили. `reinterpret_cast` тоже не сдвигает.

---
<!-- header: 7. Виртуальные функции -->

# 7. Виртуальные функции: кто выбирает вызов

| Вызов | Кто выбирает функцию | По чему |
|---|---|---|
| `obj.f()` — объект | компилятор | по типу объекта |
| `ref.f()`, `ptr->f()`, `f` не `virtual` | компилятор | по типу ссылки или указателя |
| `ref.f()`, `ptr->f()`, `f` — `virtual` | программа | по `vptr` объекта |
| `f()` в конструкторе или деструкторе базы | программа | `vptr` указывает на таблицу базы |

Всё остальное в теме — следствия этой таблицы.

---

## Задача: что напечатает

```cpp
struct Rule {
    Rule() { describe(); }
    virtual ~Rule() = default;
    virtual void describe() const { std::print("Rule "); }
    void name() const { std::print("rule "); }
};

struct ByName : Rule {
    void describe() const override { std::print("ByName "); }
    void name() const { std::print("by_name "); }
};

ByName b;
Rule& r = b;
r.describe();
r.name();
Rule copy = b;
copy.describe();
```

---

## Ответ

```
Rule ByName rule Rule
```

| Строка | Вывод | Почему |
|---|---|---|
| `ByName b;` | `Rule` | в конструкторе базы `vptr` смотрит на таблицу `Rule` |
| `r.describe();` | `ByName` | виртуальная, выбирает программа |
| `r.name();` | `rule` | не виртуальная, выбирает компилятор по `Rule&` |
| `Rule copy = b;` | — | копирующий конструктор неявный, `describe` в нём нет |
| `copy.describe();` | `Rule` | срезка (slicing): `copy` — объект `Rule` |

Четвёртая строка — ловушка внимательности: тело `Rule()` выполняется только для конструктора по умолчанию (default constructor).

---

## Задача: почему нет детекта

```cpp
struct Rule {
    virtual ~Rule() = default;
    virtual bool matches(const Event& e) const { return false; }
};

struct ByPid : Rule {
    bool matches(const Event& e) { return e.pid == 4; }
};

std::unique_ptr<Rule> rule = std::make_unique<ByPid>();
rule->matches(Event{.pid = 4});   // false
```

---

## Ответ

У `ByPid::matches` нет `const`, и сигнатура (signature) другая. Это **новая функция**, которая прячет базовую, а не переопределение (overriding). Через `Rule*` зовётся `Rule::matches`.

Без `override` gcc с `-Wall` только предупреждает:

```
warning: 'virtual bool Rule::matches(const Event&) const' was hidden
```

С `override` — ошибка компиляции:

```
error: 'bool ByPid::matches(const Event&)' marked 'override', but does not override
```

**Правило:** `override` у каждой переопределяющей функции. Он превращает опечатку в сигнатуре из тихой ошибки поведения в ошибку компиляции.

---

## Полиморфная база: проверочный список

- **Деструктор `virtual`**, если есть хоть одна виртуальная функция — иначе `delete` через указатель на базу это UB
- **`override`** у каждой переопределяющей функции
- **Чисто виртуальные функции** (pure virtual functions, `= 0`), если у базы нет разумной реализации по умолчанию
- **Хранить по указателю** — `std::vector<std::unique_ptr<Rule>>`. По значению — срезка
- **Не рассчитывать на наследника в конструкторе и деструкторе базы**: там его ещё нет или уже нет
- **`dynamic_cast` — признак того, что не хватило виртуальной функции.** Нужен там, где вопрос «кто ты» действительно нельзя задать через интерфейс

---
<!-- header: 8. Идеальная передача -->

# 8. Идеальная передача

## Обёртка, которая ничего не портит

Нужно передать аргумент дальше — в `store(Blob b)`, которая кладёт его в вектор. Счётчики в копирующем и move-конструкторе `Blob`, копий на пути от вызова до `store`:

| Обёртка | `wrap(named)` | `wrap(Blob{})` |
|---|---|---|
| `void wrap(Blob b)` | 2 | 1 |
| `void wrap(const Blob& b)` | 1 | 1 |
| две перегрузки (overloading): `const Blob&` и `Blob&&` | 1 | 0 |
| `template <typename T> void wrap(T&& b)` + `std::forward` | 1 | 0 |

Одна копия для именованного неизбежна: `store` нужна своя копия, а `named` у вызывающего остаётся.

---

## Почему не две перегрузки

Две перегрузки работают — для одного параметра. У `make_unique` их произвольное число, и каждому нужны свои две версии:

```
1 параметр  → 2 перегрузки
2 параметра → 4
3 параметра → 8
N           → 2^N
```

Шаблон с `T&&` пишет все 2^N за нас: `T` выводится по каждому аргументу отдельно, и в нём записано, чем аргумент был снаружи.

---

## Как выводится `T&&`

![width:900px](../11/img/reference-collapsing.svg)

Такой `T&&` — forwarding reference: он принимает и lvalue, и rvalue. Ссылки на ссылки сворачивает reference collapsing.

---

## `std::forward` — условный `std::move`

![width:900px](../11/img/forward-restores.svg)

**Правило:** `std::forward<T>(x)` перемещает только то, что снаружи было временным.

---

## Задача: где здесь forwarding reference

```cpp
template <typename T> void a(T&& x);                        // 1
void b(std::string&& x);                                    // 2
template <typename T> void c(const T&& x);                  // 3
template <typename T> void d(std::vector<T>&& x);           // 4
template <typename T> struct Box { void set(T&& x); };      // 5
auto&& e = make_event();                                    // 6
template <typename... Args> void f(Args&&... args);         // 7
```

---

## Ответ

Forwarding reference — **1, 6 и 7**. Остальные — rvalue-ссылки (rvalue references), и lvalue к ним не привяжется:

```
error: cannot bind rvalue reference of type 'std::string&&' to lvalue of type 'std::string'
```

Два условия сразу:

- **тип выводится из этого самого аргумента.** В `Box<T>::set` тип `T` зафиксирован ещё при инстанцировании (instantiation) класса: `Box<std::string>` даёт `set(std::string&&)`
- **форма ровно `T&&` или `auto&&`.** `const T&&` и `std::vector<T>&&` — rvalue-ссылки, хотя `T` и выводится

---

## Задача: что напечатает

```cpp
std::vector<std::string> names;

template <typename T>
void remember(T&& name) {
    names.push_back(std::move(name));
}

int main() {
    std::string name = "agent";
    remember(name);
    std::print("'{}'\n", name);
}
```

---

## Ответ

```
''
```

`std::move` безусловен: он превратил в rvalue и именованную строку вызывающего, и та опустела. Вызывающий `std::move` не писал и строку отдавать не собирался.

```cpp
names.push_back(std::forward<T>(name));
```

С `std::forward` для `remember(name)` будет копия, для `remember(std::string{"agent"})` — перемещение.

---

## Подвох: `std::forward` дважды

```cpp
template <typename T>
void remember(T&& name) {
    audit.push_back(std::forward<T>(name));   // временную — перемещает
    names.push_back(std::forward<T>(name));   // сюда приходит то, что осталось
}

remember(std::string{"agent"});   // audit: "agent", names: ""
remember(n);                      // audit: "svc",   names: "svc"
```

Сам `std::forward` ничего не опустошает — это каст (cast). Но для временного аргумента он даёт rvalue, и первый `push_back` забирает строку себе. С именованным аргументом оба раза копия, и тест на нём ошибку не покажет.

**Правило:** `std::forward` — только в последнем использовании параметра. До него параметр используют по имени, как обычное lvalue.

---
<!-- header: 9. Утилитарные типы -->

# 9. Утилитарные типы и время жизни данных

| Тип | Владеет данными | Может быть пустым |
|---|---|---|
| `std::string`, `std::vector<T>` | да | — |
| `std::string_view`, `std::span<T>` | **нет**, только смотрит | — |
| `std::optional<T>` | да, `T` лежит внутри | да: «нет значения» |
| `std::expected<T, E>` | да, внутри `T` или `E` | вместо значения — ошибка |

`string_view` и `span` — это view: пара «указатель, длина» без владения. Данные обязаны пережить view, и проверять это за вас никто не будет.

---

## Задача: какие `string_view` висят

```cpp
std::string make_name();

std::string_view a = make_name();                        // 1
std::string s = make_name();
std::string_view b = s;                                  // 2
std::string_view c = s.substr(0, 3);                     // 3
std::string_view d = std::string_view{s}.substr(0, 3);   // 4
s += "_and_a_long_suffix";                               // 5: что с b и d?
```

---

## Ответ

| Строка | | Почему |
|---|---|---|
| 1 | висит (dangling) | временная строка умерла в конце выражения |
| 2 | ok | смотрит в живую `s` |
| 3 | висит | `std::string::substr` возвращает **новую** временную строку |
| 4 | ok | `string_view::substr` смотрит в ту же память |
| 5 | `b` и `d` висят | `s` выросла и могла переехать в новый буфер |

g++ с `-Wall -Wextra` не предупредил ни о строке 1, ни о строке 3. Висячий `string_view` компилируется молча.

То же со `span`: после `pids.push_back(...)` он может смотреть в освобождённый буфер.

---

## Цепочка вместо лесенки проверок

```cpp
enum class ParseError { kNoPid, kNotANumber, kUnknownPid };
std::expected<int, ParseError> parse_pid(std::string_view line);
std::expected<Process, ParseError> find_process(int pid);

auto name = parse_pid(line)
                .and_then(find_process)
                .transform([](const Process& p) { return p.name; });
```

| `line` | `name` |
|---|---|
| `"pid=1042"` | `"svc_host"` |
| `"pid=7"` | ошибка `kUnknownPid` |
| `"pid=x"` | ошибка `kNotANumber` |
| `"name=a"` | ошибка `kNoPid` |

Первая ошибка обрывает цепочку и едет до конца как есть.

---
<!-- header: 10. Как устроен optional -->

# 10. Как устроен `optional`

## Почему не поле и флаг

```cpp
template <typename T>
struct NaiveOptional {
    bool has_value_{};
    T value_{};          // конструируется всегда — даже когда «пусто»
};
```

- `T` без конструктора по умолчанию сюда не положить
- Пустой `NaiveOptional` всё равно построил `T`: заплатил за аллокацию, открыл файл, напечатал в лог

---

## `std::optional` строит `T` только по требованию

```cpp
std::optional<Tracer> o;    //                 ничего
o.emplace("rule");          // +rule
o = std::nullopt;           // -rule
```

| Тип | `sizeof` на gcc |
|---|---|
| `std::optional<bool>` | 2 |
| `std::optional<int>` | 8 |
| `std::optional<double>` | 16 |
| `std::optional<std::string>` | 40, при `sizeof(std::string)` == 32 |

---

## Набросок: поля, конструктор, деструктор

```cpp
template <typename T>
class Optional {
public:
    Optional() {}                    // value_ не конструируется
    ~Optional() { reset(); }         // разрушается, только если есть
    void reset() {
        if (has_value_) {
            std::destroy_at(&value_);
            has_value_ = false;
        }
    }
private:
    union {
        T value_;                    // поле union компилятор не создаёт сам
    };
    bool has_value_{};
};
```

`union` и `destroy_at` в курсе не было: это набросок, на экзамен не выносится.

---

## Набросок: `emplace`

```cpp
template <typename... Args>
void emplace(Args&&... args) {
    reset();
    std::construct_at(&value_, std::forward<Args>(args)...);
    has_value_ = true;
}
```

- `construct_at` (в курсе не было) строит объект **в уже существующей памяти** — в той, что лежит внутри `Optional`
- Аргументы доходят до конструктора `T` через идеальную передачу (раздел 8): временные перемещаются, именованные копируются
- **`*o` у пустого — UB:** живого объекта в памяти нет, есть только байты. `o.value()` проверяет флаг и бросает
- Настоящий устроен так же: в libstdc++ значение лежит в `union`

---
<!-- header: 11. Алгоритмы -->

# 11. Алгоритмы и их предусловия

## Задача: какие алгоритмы здесь написаны руками

```cpp
int n = 0;
for (const Event& e : batch) {
    if (e.suspicious) { ++n; }
}

bool found = false;
for (const Event& e : batch) {
    if (e.pid == pid) { found = true; break; }
}

std::vector<int> pids;
for (const Event& e : batch) {
    pids.push_back(e.pid);
}
```

---

## Ответ

```cpp
auto n = std::count_if(batch.begin(), batch.end(),
                       [](const Event& e) { return e.suspicious; });

bool found = std::any_of(batch.begin(), batch.end(),
                         [pid](const Event& e) { return e.pid == pid; });

std::vector<int> pids;
std::transform(batch.begin(), batch.end(), std::back_inserter(pids),
               [](const Event& e) { return e.pid; });
```

Имя алгоритма называет условие задачи: «сколько», «есть ли», «преобразовать каждое». Цикл заставляет читателя восстанавливать это по телу.

---

## Задача: что напечатает

```cpp
std::vector<int> v{1, 2, 3, 2, 5};
auto it = std::remove(v.begin(), v.end(), 2);
std::print("{} {}\n", v.size(), it - v.begin());   // A

std::vector<double> scores{0.5, 0.5, 0.5};
auto total = std::accumulate(scores.begin(), scores.end(), 0);
std::print("{}\n", total);                         // B

int seen = 0;
std::for_each(v.begin(), v.end(), [seen](int) mutable { ++seen; });
std::print("{}\n", seen);                          // C
```

---

## Ответ

```
5 3
0
0
```

- **A.** `remove` сдвигает оставшиеся вперёд и возвращает новый конец, но размер не меняет: он не знает, что за контейнер перед ним. Удаляет `erase` или сразу `std::erase(v, 2)`
- **B.** Тип накопителя — тип начального значения. `0` — это `int`: `0 + 0.5` обрезается до `0` на каждом шаге. Нужно `0.0`
- **C.** Захват по значению: `mutable` меняет копию внутри замыкания (closure), а не `seen`. Нужен захват по ссылке `[&seen]`

Ни одна строка не дала предупреждения с `-Wall -Wextra`.

---

## Алгоритм не проверяет предусловия

```cpp
std::vector<int> pids{5, 1, 4, 2, 3};
std::binary_search(pids.begin(), pids.end(), 5);   // false — хотя 5 первый
```

Бинарный поиск требует отсортированного диапазона. На неотсортированном он не падает и не предупреждает — он отвечает неправильно.

```cpp
std::sort(rules.begin(), rules.end(),
          [](const Rule& a, const Rule& b) { return a.priority <= b.priority; });
```

Компаратор `sort` обязан задавать строгий слабый порядок (strict weak ordering): `cmp(x, x)` всегда `false`. С `<=` это нарушено — UB. На gcc вектор из 200 одинаковых правил с таким компаратором роняет программу.

**Правило:** у каждого алгоритма есть предусловия, и проверять их — работа вызывающего.

---

## Строгий слабый порядок: три требования

| Требование | Что значит | Чем нарушают |
|---|---|---|
| иррефлексивность | `cmp(a, a)` всегда `false` | `<=` вместо `<` |
| транзитивность | `cmp(a, b)` и `cmp(b, c)` ⇒ `cmp(a, c)` | по кругу: камень < ножницы < бумага < камень |
| транзитивность эквивалентности | `a ~ b` и `b ~ c` ⇒ `a ~ c` | допуск: `a.time_ms < b.time_ms - 100` |

`a ~ b` — эквивалентны: ни `cmp(a, b)`, ни `cmp(b, a)`. С допуском в 100 мс 0 ~ 80 и 80 ~ 160, но 0 < 160.

Асимметрия — `cmp(a, b)` ⇒ `!cmp(b, a)` — следует из первых двух. Антисимметричность — свойство нестрогого `<=`, к компаратору она не относится.

В лекциях этого не было, на экзамен не выносится. Как строгий слабый порядок ломает NaN — дополнительный материал `extra/numbers/`.

---
<!-- header: 12. Экзамен -->

# 12. Экзамен

- **Три вопроса из разных блоков курса:** на 3–4, на 5–7 и на 8–10 баллов — те же столбцы, что в списке тем `exam/topics.md`
- **Подготовка — около 30 минут** на все три. Пользоваться можно любыми материалами
- **Отвечаете устно и лично.** Экзаменатор проверяет глубину вопросами, чаще всего — вариацией кода прямо на ходу: «а если здесь убрать `const`?»
- **Вопрос — практика, а не пересказ:** найти ошибку, предсказать вывод, исправить, дописать. Код до 15 строк — как задачи этой лекции

---

## Как ставится оценка

Каждый вопрос оценивается от 0 до 5:

| | |
|---|---|
| **5** | ответил полностью, включая вопросы на глубину |
| **4** | ответил, с мелкими пробелами |
| **3** | основное верно, глубже не пошёл |
| **1–2** | отдельные верные мысли |
| **0** | не ответил — или пересказал написанное, но ни на один вопрос на глубину не ответил |

Три оценки складываются с весами — сложный вопрос весит больше:

```
P = (4·В1 + 6·В2 + 9·В3) / 5        от 0 до 19
```

---

## Из очков — в оценку

```
P ≤ 4:        оценка = P
4 < P ≤ 10:   оценка = 4 + ⌊(P − 4) / 2⌋
P > 10:       оценка = 7 + ⌊(P − 10) / 3⌋
```

| В1 · В2 · В3 | Очки | Оценка |
|---|---|---|
| 5 · 5 · 5 | 19 | 10 |
| 5 · 5 · 3 | 15,4 | 8 |
| 5 · 5 · 0 | 10 | 7 |
| 5 · 3 · 0 | 7,6 | 5 |
| 5 · 0 · 0 | 4 | 4 |
| 0 · 5 · 5 | 15 | 8 |

Десятка — только за три вопроса на 5.

---

## Автоматы

Оценка автомата — **среднее трёх оценок за контрольные работы** и **+1 балл за хорошо выполненные домашние задания**. От 5 до 7 — автомат 5–7, от 8 — автомат 8–10.

- **Автомат 5–7** засчитывает первый вопрос на 5: отвечаете на второй и третий
- **Автомат 8–10** засчитывает первые два на 5: отвечаете только на третий
- **Ниже категории автомата оценка не опускается:** с автоматом 5–7 — не ниже 5, с автоматом 8–10 — не ниже 8

Третий вопрос засчитывается, даже если второй провален: забытая тема — это одна тема, и второй ответ из-за неё не обесценивается.

---

## Как готовиться

- **Список тем — `exam/topics.md`**, или `topics.html` с поиском и разбивкой по уровням. Строка таблицы — параграф конспекта
- **Каждую тему — кодом.** Написать пример, предсказать вывод, запустить, сравнить. Экзаменатор будет менять код на ходу, и выученный ответ этого не переживёт
- **Задачи этой лекции — образец формата:** если какая-то не решилась сразу, ваша тема для повторения найдена

---
<!-- header: Итоги -->

# Итоги лекции

- **`const`** до `*` защищает данные, после `*` — сам указатель; **`static`** отвечает на три разных вопроса: кому видно, сколько живёт, сколько копий
- **Linkage:** всё, что нужно одному `.cpp`, — в безымянное пространство имён
- **Раскрутка стека** разрушает только созданное; деструктор недостроенного объекта не вызывается
- **Граница C:** объект живёт дольше подписки и не переезжает, исключение ловится в трамплине
- **Upcast ко второй базе** сдвигает адрес; из `void*` приводят к тому типу, который туда положили
- **Виртуальный вызов** выбирает программа по `vptr`; всё остальное — компилятор
- **`std::forward`** — условный `std::move`, только для выведенного `T&&`
- **`string_view` и `span`** не переживают данные; **`optional`** — `T` и флаг, без кучи (heap)
- **Алгоритмы** не проверяют предусловия

---

# Дальше

Дальше — **экзамен**. Список тем — `exam/topics.md`.

За рамками курса осталось то, что стоит изучать дальше самостоятельно:

- `std::variant` и `std::visit`, exception safety
- Умные указатели (smart pointers) изнутри: control block, `weak_ptr`
- Многопоточность: `std::thread`, `std::mutex`, модель памяти (memory model)
- Концепты (concepts), ranges глубоко, аллокаторы (allocators), `constexpr` глубоко
