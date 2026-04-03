#include "Settings.h"

using namespace std;

// Конструктор по умолчанию с инициализацией настроек
Settings::Settings()
    : ignore_case(true),               // Игнорировать регистр по умолчанию
    ignore_numbers(true),            // Игнорировать числа по умолчанию
    ignore_special_chars(true),      // Игнорировать спецсимволы по умолчанию
    ignore_foreign_language(false),  // Не игнорировать иностранные слова по умолчанию
    top_n(10) {}                     // Топ-10 по умолчанию

// Получение настройки "игнорировать регистр"
bool Settings::getIgnoreCase() const {
    return ignore_case;
}

// Получение настройки "игнорировать числа"
bool Settings::getIgnoreNumbers() const {
    return ignore_numbers;
}

// Получение настройки "игнорировать спецсимволы"
bool Settings::getIgnoreSpecialChars() const {
    return ignore_special_chars;
}

// Получение настройки "игнорировать иностранные слова"
bool Settings::getIgnoreForeignLanguage() const {
    return ignore_foreign_language;
}

// Получение количества элементов в топ-списках
int Settings::getTopN() const {
    return top_n;
}

// Установка настройки "игнорировать регистр"
void Settings::setIgnoreCase(bool value) {
    ignore_case = value;
}

// Установка настройки "игнорировать числа"
void Settings::setIgnoreNumbers(bool value) {
    ignore_numbers = value;
}

// Установка настройки "игнорировать спецсимволы"
void Settings::setIgnoreSpecialChars(bool value) {
    ignore_special_chars = value;
}

// Установка настройки "игнорировать иностранные слова"
void Settings::setIgnoreForeignLanguage(bool value) {
    ignore_foreign_language = value;
}

// Установка количества элементов в топ-списках
void Settings::setTopN(int value) {
    // Защита от некорректных значений (минимум 1)
    top_n = (value < 1) ? 10 : value;
}

// Отображение текущих настроек в консоли
void Settings::display() const {
    cout << "\n=== НАСТРОЙКИ АНАЛИЗА ===\n";
    cout << "1. Игнорировать регистр: " << (ignore_case ? "ВКЛ" : "ВЫКЛ") << '\n';
    cout << "2. Игнорировать числа: " << (ignore_numbers ? "ВКЛ" : "ВЫКЛ") << '\n';
    cout << "3. Игнорировать спецсимволы: " << (ignore_special_chars ? "ВКЛ" : "ВЫКЛ") << '\n';
    cout << "4. Игнорировать иностранные слова: " << (ignore_foreign_language ? "ВКЛ" : "ВЫКЛ") << '\n';
    cout << "5. Количество топов (N): " << top_n << '\n';
}