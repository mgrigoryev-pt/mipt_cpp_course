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

# Лекция 10.

## Лямбды и `std::function`

---

# План

1. Лямбды как функторы
2. Списки захвата
3. Лямбды как объекты
4. Захват полей класса и `this`
5. Захват с инициализацией (C++14)
6. Шаблонные лямбды
7. `std::function` — универсальный callable
8. Лямбда и C-API: контекст через `void*`

---
<!-- header: 1. Лямбды как функторы -->

# 1. Лямбды как функторы

К этому моменту мы знаем:

- Функторы (лекция 5): класс с `operator()` ведёт себя как функция и может иметь состояние
- Шаблоны (лекции 8–9): можно писать обобщённый код

**Лямбда** — синтаксический сахар над **функтором** (function object), который компилятор генерирует за вас.

```cpp
auto add5 = [](int x) { return x + 5; };
add5(10);     // 15
```

`add5` — **замыкание** (closure): объект класса с `operator()`.

---

## Что компилятор разворачивает

```cpp
auto add5 = [](int x) { return x + 5; };
```

эквивалентно примерно:

```cpp
class __Lambda_42 {
public:
    auto operator()(int x) const { return x + 5; }
};

__Lambda_42 add5;
```

Каждая лямбда — **отдельный тип**. Даже две лямбды с одинаковым телом имеют разные типы.

---

## Зачем это нужно

Лямбды короткие и **локальные**:

```cpp
std::vector<int> v = {3, 1, 4, 1, 5};
std::sort(v.begin(), v.end(), [](int a, int b) { return a > b; });
```

vs. отдельный класс:

```cpp
struct DescendingCmp {
    bool operator()(int a, int b) const { return a > b; }
};
std::sort(v.begin(), v.end(), DescendingCmp{});
```

Одинаковый результат, лямбда выразительнее.

---
<!-- header: 2. Списки захвата -->

# 2. Списки захвата

Лямбда может **захватить** локальные переменные:

```cpp
int x = 10;
auto add_x = [x](int n) { return n + x; };
add_x(5);   // 15
```

`[x]` — это **список захвата**.

---

## Захват — это поле замыкания

![width:900px](img/closure-fields.svg)

Сколько захватов — столько полей, и от них зависит `sizeof` замыкания.

---

## По значению и по ссылке

```cpp
int x = 10;
auto by_val = [x](int n) { return n + x; };       // копия x
auto by_ref = [&x](int n) { return n + x; };      // ссылка на x
x = 100;
```

![width:860px](img/capture-value-ref.svg)

---

## Захват по умолчанию

```cpp
int a = 1, b = 2;

auto f1 = [=](int n) { return n + a + b; };   // все локальные по значению
auto f2 = [&](int n) { a = b = n; return a; };// все локальные по ссылке
auto f3 = [=, &b](int n) { b = n; return a; };// a по значению, b по ссылке
```

`[=]` — захват **всех** по значению.
`[&]` — захват **всех** по ссылке.
Можно комбинировать: `[=, &b]` — все по значению, кроме `b`.

В современном стиле часто избегают `[=]` и `[&]` — лучше явный список захвата.

---

## Подвох: висячая ссылка (dangling reference)

```cpp
auto make_lambda() {
    int x = 10;
    return [&x] { return x; };     // x умрёт после возврата!
}
auto f = make_lambda();
f();    // UB
```

![width:860px](img/dangling-capture.svg)

**Правило:** если лямбда переживёт текущую функцию — захватывайте по значению.

---
<!-- header: 3. Лямбды как объекты -->

# 3. Лямбды как объекты

Поскольку лямбда — это объект, её можно:

```cpp
auto f = [](int x) { return x * 2; };

f(5);                  // вызов
auto g = f;            // копия (если захваты копируются)
sizeof(f);             // размер — определяется захватами
```

Лямбда без захватов имеет **размер 1 байт** (пустой класс).
С захватами — размер зависит от типов и числа захваченных переменных.

---

## `auto` обязателен

У типа замыкания нет имени, которое можно написать руками:

```cpp
auto f = [](int x) { return x * 2; };       // ok, auto
SomeType f = [](int x) { return x * 2; };   // невозможно — нет имени типа
```

Поэтому лямбды всегда живут под `auto`. Если нужно передать лямбду как параметр функции — есть `std::function` (см. дальше) или шаблоны.

---

## `decltype` для типа замыкания

Если всё-таки нужно **сослаться на тип** лямбды (как на шаблонный аргумент, как тип поля), есть `decltype(expr)` — оно даёт «тип выражения»:

```cpp
auto cmp = [](int a, int b) { return a > b; };

std::set<int, decltype(cmp)> s(cmp);     // тип компаратора set'а
std::priority_queue<int, std::vector<int>, decltype(cmp)> q(cmp);
```

`decltype(cmp)` — это тот самый тип замыкания. Полный разбор `decltype` (как и `auto`) — на лекции 12.

---

## Лямбда без захватов преобразуется в указатель

Только лямбды **без захватов** неявно преобразуются в обычный указатель на функцию:

```cpp
auto plain = [](int x) { return x * 2; };
int (*fp)(int) = plain;        // ok, преобразование

auto capturing = [n = 5](int x) { return x + n; };
int (*fp2)(int) = capturing;   // CE: нельзя
```

Это полезно для работы с C-API, которые ожидают указатель на функцию. Что делать, если захваты всё-таки нужны — раздел 8.

---

## Откуда берётся преобразование

Компилятор дописывает в тип замыкания **оператор преобразования** (conversion operator) — метод `operator T()`:

```cpp
class __Lambda_43 {
public:
    using Fn = int (*)(int);

    int operator()(int x) const { return invoke(x); }
    operator Fn() const { return &invoke; }   // замыкание → указатель
private:
    static int invoke(int x) { return x * 2; }   // тело лямбды
};
```

`invoke` статическая: у неё нет `this`, и полей она не видит. Поэтому с захватами такой функции не построить.

---

## Оператор преобразования в своём классе

```cpp
class Handle {                       // explicit Handle(int fd)
public:
    explicit operator bool() const { return fd_ >= 0; }
private:
    int fd_{-1};
};

if (log) { /* ... */ }               // ok
if (!log || !sock) return;           // ok
bool ok = log;                       // CE: нужен static_cast
int n = log + sock;                  // CE, а без explicit — 2
```

- `explicit` — по той же причине, что у конструктора (лекция 4): без него `Handle` молча превращается в число
- В `if`, `while`, `!`, `&&`, `||` и `?:` он вызывается сам — **контекстное преобразование** (contextual conversion). Так проверяют `std::function`, `unique_ptr`, `optional`

---
<!-- header: 4. Захват полей -->

# 4. Захват полей класса и `this`

Внутри метода класса захват полей работает **через `this`**:

```cpp
class Counter {
    int count_ = 0;
public:
    auto make_incrementer() {
        return [this] { ++count_; };   // захватили this
    }
};
```

`[this]` — захват указателя на объект. Лямбда видит **все поля и методы** через `this`, как обычный метод.

---

## Подвох с `this`

`[this]` — это указатель. Если объект умрёт раньше лямбды — UB:

```cpp
auto f = []() {
    Counter c;
    return c.make_incrementer();   // лямбда захватила &c
};                                  // c умирает здесь

f()();   // UB: используем умерший объект
```

С C++17 есть `[*this]` — захват **копии** всего объекта: `return [*this] { ... };`

---

## `[this]` и `[*this]`: что лежит в замыкании

![width:900px](img/this-capture.svg)

`[this]` — восемь байт адреса, `[*this]` — весь объект внутри замыкания.

---
<!-- header: 5. Захват с инициализацией -->

# 5. Захват с инициализацией (C++14)

Можно создать **новое имя** в захвате с произвольным выражением (init-capture):

```cpp
int x = 10;
auto f = [y = x * 2](int n) { return n + y; };   // y = 20
f(5);   // 25
```

Это особенно полезно для **move-захвата** (мы это увидим в лекции про move):

```cpp
auto ptr = std::make_unique<int>(42);
auto f = [p = std::move(ptr)] { return *p; };
// теперь ptr пуст, p — внутри лямбды
```

`std::unique_ptr` не копируется — и только такой захват позволяет его забрать.

---
<!-- header: 6. Шаблонные лямбды -->

# 6. Шаблонные лямбды

С C++14 — лямбды с `auto` параметром:

```cpp
auto print = [](auto x) { std::cout << x << ' '; };
print(42);        // int
print(3.14);      // double
print("hello");   // const char*
```

`auto` здесь — синоним `typename T` для шаблонной функции. Компилятор генерирует **шаблонный `operator()`** в типе замыкания:

```cpp
template <typename T>
auto operator()(T x) { ... }
```

---

## Явный шаблон (C++20)

С C++20 можно писать шаблонный синтаксис прямо в лямбде:

```cpp
auto first = []<typename T>(const std::vector<T>& v) {
    return v.front();
};

first(std::vector{1, 2, 3});   // int
```

Полезно, когда нужно достать тип `T` из контейнера или ограничить его концептом (concept).

---
<!-- header: 7. std::function -->

# 7. `std::function` — универсальный callable

У каждой лямбды свой тип. А что если нужно **хранить** разные лямбды в одной переменной или передать в функцию?

```cpp
std::vector<???> callbacks;     // что положить — все лямбды разных типов
```

Решение — **`std::function<Sig>`**: обёртка с type erasure для любого callable.

---

## Использование

```cpp
#include <functional>

std::function<int(int, int)> op;     // принимает любой callable (int, int) → int

op = [](int a, int b) { return a + b; };   // лямбда
std::cout << op(3, 5) << '\n';             // 8

int sub(int a, int b) { return a - b; }
op = sub;                                   // обычная функция
std::cout << op(10, 3) << '\n';            // 7

struct Functor { int operator()(int a, int b) { return a * b; } };
op = Functor{};                             // функтор
std::cout << op(4, 6) << '\n';             // 24
```

---

## Type erasure руками: база и наследник

**Type erasure** собирается из виртуальной функции (virtual function; лекция 7) и шаблона (лекция 8). Для сигнатуры (signature) `int(int, int)`:

```cpp
class ICallable {                        // шаг 1: «вызови меня»
public:
    virtual ~ICallable() = default;
    virtual int call(int a, int b) = 0;
};

template <typename F>                    // шаг 2: наследник под тип цели
class CallableHolder : public ICallable {
public:
    explicit CallableHolder(F f) : f_(f) {}
    int call(int a, int b) override { return f_(a, b); }
private:
    F f_{};
};
```

Лямбда унаследоваться от базы не может — наследника за неё делает шаблон.

---

## Type erasure руками: обёртка

```cpp
class BinaryOp {                         // шаг 3: снаружи один тип
public:
    template <typename F>
    BinaryOp(F f) : impl_(std::make_unique<CallableHolder<F>>(f)) {}

    int operator()(int a, int b) const { return impl_->call(a, b); }
private:
    std::unique_ptr<ICallable> impl_{};
};

std::vector<BinaryOp> ops;
ops.push_back([](int a, int b) { return a + b; });   // лямбда
ops.push_back(sub);                                    // функция
ops.push_back(Functor{});                              // функтор
```

Тип цели известен **только в шаблонном конструкторе**. Дальше он стёрт: осталась таблица виртуальных функций наследника.

---

## Что стёрто и что осталось

![width:900px](img/type-erasure.svg)

- `sizeof(BinaryOp)` — один указатель, какой бы ни была цель
- `const` у обёртки не распространяется на цель: зовётся и `mutable`-лямбда
- Не копируется: внутри `unique_ptr`

---

## Что внутри

`std::function` — та же схема. Сигнатура — параметр шаблона, `function<R(Args...)>` (лекция 9); маленькая цель лежит в буфере внутри обёртки, без кучи (heap).

![width:880px](img/function-inside.svg)

---

## Цена универсальности

- **Выделение в куче** (heap), если callable не влез в SBO-буфер (~16 байт)
- **Косвенный вызов** (indirect call) вместо встроенного тела
- Дороже лямбды-функтора, если тип известен на компиляции

**Правило:**

- Тип callable **известен и нужен один тип** → шаблонный параметр или лямбда напрямую
- Нужно **хранить разные** callable в одной переменной/контейнере → `std::function`

---

## Цель обязана копироваться

```cpp
struct FileWriter {
    std::ofstream out;                   // копировать нельзя
    explicit FileWriter(const std::string& p) : out(p) {}
    void operator()(int v) { out << v << '\n'; }
};

std::function<void(int)>           f = FileWriter{"a.log"};  // ошибка
std::move_only_function<void(int)> g = FileWriter{"a.log"};  // C++23, ок
```

`std::function` копируется сам — значит обязана копироваться и цель. Функтор с потоком или с захваченным `unique_ptr` внутрь не кладётся.

`std::move_only_function` этого не требует, но её `operator()` — **без `const`**: через `const&` не вызвать.

**Правило:** все цели копируются → `std::function`; есть владеющая ресурсом (ownership) → `std::move_only_function`.

---

## `std::function` в API

```cpp
class EventBus {
public:
    void subscribe(std::function<void(const Event&)> handler);
};

// каждый подписчик решает сам, что делать с событием
bus.subscribe([&](const Event& e) { rules.Check(e); });
bus.subscribe([&](const Event& e) { stats.Count(e); });
bus.subscribe(&write_to_log);          // и обычная функция тоже
```

`std::function` — стандартный способ принять «любой callable» в **API классов**: `EventBus` не может быть шаблоном по типам всех подписчиков, ведь их список собирается в рантайме.

В шаблонном коде обычно лучше template-параметр для callable — без type erasure.

---
<!-- header: 8. Лямбда и C-API -->

# 8. Лямбда и C-API: контекст через `void*`

Так подписываются на поток событий системные и сторонние C-библиотеки:

```cpp
struct lib_event { int pid; const char* name; };

void lib_subscribe(void (*cb)(const lib_event*, void*), void* ctx);
void lib_poll();   // разобрать накопленные события, на каждое — cb(&e, ctx)
```

У указателя на функцию **нет состояния** — это просто адрес кода. Поэтому контекст едет вторым параметром: библиотека вернёт `ctx` без изменений в каждый вызов колбэка (callback).

Лямбда с захватом `[this]` сюда не преобразуется: захват — **поле** замыкания, перед нами объект, а не адрес кода (раздел 3).

---

## Трамплин

**Трамплин** (trampoline) — статическая функция нужной сигнатуры (signature): приводит `ctx` к типу объекта и зовёт метод. Так агент практикума подписан на `os.h` с занятия 2.1.

```cpp
class Collector {
public:
    void subscribe() { lib_subscribe(&trampoline, this); }
private:
    void on_event(const lib_event& e) { /* обычный C++-код */ }
    static void trampoline(const lib_event* e, void* ctx) noexcept {
        try {
            static_cast<Collector*>(ctx)->on_event(*e);
        } catch (...) { /* запомнить ошибку в объекте */ }
    }
};
int main() {
    Collector collector;
    collector.subscribe();
    lib_poll();
}
```

---

## Как идут вызовы

![width:820px](img/trampoline-calls.svg)

---

## Что соблюдать на границе C

- **Время жизни (lifetime) объекта длиннее подписки.** В `ctx` уезжает голый адрес: локальный или временный передавать нельзя, отписка — до разрушения, обычно в деструкторе
- **Объект не переезжает.** После регистрации его не перемещают, и адрес элемента вектора не годится: при росте буфер переедет
- **Исключение не выходит наружу.** Раскрутка стека (stack unwinding) сквозь кадры C — UB, поэтому `noexcept` и `catch (...)` внутри трамплина
- **Без захватов трамплин не нужен:** такая лямбда сама преобразуется в указатель на функцию

Путь вызова, полный пример и разбор каждого подвоха — в конспекте, раздел 8.

---
<!-- header: Итоги -->

# Итоги лекции

- **Лямбда — функтор, сгенерированный компилятором.** Объект — замыкание, его класс — тип замыкания
- **Каждая лямбда — отдельный тип.** Хранится только под `auto`
- **Без захватов** — преобразуется в указатель на функцию: оператор преобразования
- **Списки захвата:** по значению `[x]`, по ссылке `[&x]`, по умолчанию `[=]`/`[&]`. Захват по ссылке требует следить за временем жизни
- **Захват с инициализацией** `[y = expr]` — для move и для произвольных выражений
- **`[this]`** — захват объекта. `[*this]` (C++17) — копия
- **Шаблонные лямбды:** `auto` параметр или явный `<typename T>` в C++20
- **`std::function`** — type erasure: база с виртуальным `call`, шаблонный наследник, указатель на базу. Цена — куча + косвенный вызов
- **C-API:** контекст через `void*` + статический **трамплин**. Объект должен пережить подписку и не бросать исключений наружу

---

# Дальше

Следующая лекция — **move-семантика и идеальная передача** (move semantics, perfect forwarding):

- Зачем нужна move-семантика (проблема с копированием)
- `std::move`, категории значения (value categories): lvalue / rvalue
- Move-конструктор (move constructor) и move-`operator=`
- Правило пяти (rule of five) и специальные функции-члены (special member functions)
- Исправление вектора
