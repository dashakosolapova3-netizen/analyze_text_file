#pragma once

#include <iostream>


class Settings {
private:
    bool ignore_case;              // Игнорировать регистр букв
    bool ignore_numbers;           // Игнорировать числа
    bool ignore_special_chars;     // Игнорировать специальные символы
    bool ignore_foreign_language;  // Игнорировать иностранные слова
    int top_n;                     // Количество элементов в топах

public:
    // Конструктор по умолчанию

    Settings();

    //Геттеры
    bool getIgnoreCase() const;
    bool getIgnoreNumbers() const;
    bool getIgnoreSpecialChars() const;
    bool getIgnoreForeignLanguage() const;
    int getTopN() const;

    //Сеттеры
    void setIgnoreCase(bool value);
    void setIgnoreNumbers(bool value);
    void setIgnoreSpecialChars(bool value);
    void setIgnoreForeignLanguage(bool value);
    void setTopN(int value);

    //Выводит текущие настройки на экран
    void display() const;
};