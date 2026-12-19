# Тестирование виртуальной машины

Тестовый набор построен на базе фреймворка **GoogleTest (GTest)** и предназначен для проверки всех подсистем проекта: компилятора (лексер, парсер, генератор), загрузчика байт-кода, статического верификатора, исполнительного ядра, виртуальной кучи и сборщика мусора.

## Структура тестов

Все тестовые файлы располагаются в директории `tests/` и собираются в единый исполняемый файл `vm_tests`:

| Файл | Тестовые наборы (`Test Suites`) | Проверяемые модули | Основные сценарии |
|---|---|---|---|
| `tests/vm_tests.cpp` | `HeapTest`, `VerifierTest`, `GCTest`, `IntegrationTest`, `VMRuntimeTest` | Связка всех подсистем | Базовое выделение памяти, пометка достижимых объектов в GC, сквозной запуск Go-программ, деление на ноль |
| `tests/test_loader.cpp` | `LoaderTest` | `src/loader/` | Парсинг `.vm` файлов, комментариев и констант, обратная сериализация (`program_to_text`), обработка некорректных операндов и переполнений полей |
| `tests/test_vm_core.cpp` | `VMCoreTest` | `src/core/`, `src/heap/`, `src/gc/` | Выполнение всех опкодов (арифметика, логика, сдвиги, расширения, `LOAD`/`STORE` 8–64 бит), ввод-вывод, граничные случаи `NaN`/`Inf`, переполнение стека вызовов, дефрагментация кучи (`compress`) и циклические ссылки |
| `tests/test_verifier.cpp` | `VerifierSuite` | `src/verifier/` | Построение CFG, поиск недостижимого кода и бесконечных циклов, проверка инициализации регистров, вывод и слияние типов (`Any`), построение карты корней (`RootMap`) |
| `tests/test_compiler.cpp` | `CompilerSuite` | `src/compiler/` | Лексический и синтаксический разбор подмножества Go, структуры, указатели, функции, циклы `for`, ветвления `if/else`, составные присваивания и обработка синтаксических/семантических ошибок |

## Сборка и запуск тестов

### Обычный запуск
```bash
cmake -S . -B build
cmake --build build
./build/vm_tests
```

В Windows (MinGW):
```powershell
cmake -S . -B build
cmake --build build
.\build\vm_tests.exe
```

### Запуск через CTest
```bash
ctest --test-dir build --output-on-failure
```

## Анализ покрытия кода (Code Coverage)

Для сбора статистики покрытия используется компиляция с флагом `--coverage` (`gcov`) и генератор отчётов **`gcovr`**. Перед повторным прогоном рекомендуется очищать старые файлы профилирования (`.gcda`):

```powershell
Get-ChildItem -Path build -Recurse -Filter "*.gcda" | Remove-Item
.\build\vm_tests.exe
python -m gcovr --root . --filter "src/" --exclude "src/main.cpp" --exclude-throw-branches --exclude-unreachable-branches --html-details build\coverage.html
```

### Показатели покрытия
* **Покрытие строк (`Lines`):** ~89.5% (ключевые модули `vm.cpp`, `heap.cpp`, `gc.cpp`, `verifier.cpp` — 92–97%)
* **Покрытие функций (`Functions`):** 97.0%
* **Покрытие веток (`Branches`):** ~79.0% (в `verifier.cpp` — более 90%)
