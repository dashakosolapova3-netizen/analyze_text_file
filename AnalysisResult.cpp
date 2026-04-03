#include "AnalysisResult.h"

#include <algorithm>
#include <iostream>
#include <iomanip>
#include <windows.h>
#include <clocale>

using namespace std;

// Конструктор по умолчанию: инициализация всех полей нулевыми значениями
AnalysisResult::AnalysisResult()
    : sentence_count(0), total_words(0), ok(false) {}

// Геттер для получения подсчёта слов
const map<string, int>& AnalysisResult::getWordCounts() const {
    return word_counts;
}

// Геттер для получения количества предложений в анализируемом тексте
int AnalysisResult::getSentenceCount() const {
    return sentence_count;
}

// Геттер для получения общего количества слов в тексте
int AnalysisResult::getTotalWords() const {
    return total_words;
}

// Геттер для получения имени файла, который анализировался
string AnalysisResult::getSourceName() const {
    return source_name;
}

// Проверка успешности выполнения анализа (true если анализ прошёл без ошибок)
bool AnalysisResult::isOk() const {
    return ok;
}

// Получение текста ошибки, если она есть
string AnalysisResult::getError() const {
    return error;
}

// Получение количества уникальных слов
int AnalysisResult::getUniqueWordsCount() const {
    return (int)word_counts.size();
}

void AnalysisResult::setSourceName(const string& name) {
    source_name = name;
}

// Установка статуса выполнения анализа
void AnalysisResult::setOk(bool value) {
    ok = value;
}

// Установка текста ошибки (если анализ не удался)
void AnalysisResult::setError(const string& err) {
    error = err;
}

// Очистка всех данных анализатора, сброс к начальному состоянию
void AnalysisResult::clear() {
    word_counts.clear();
    sentence_count = 0;
    total_words = 0;
    source_name.clear();
    ok = false;
    error.clear();
}

// Увеличение счётчика предложений на 1
void AnalysisResult::incrementSentenceCount() {
    sentence_count++;
}

// Увеличение общего счётчика слов на 1
void AnalysisResult::incrementTotalWords() {
    total_words++;
}

// Добавление слова в статистику
void AnalysisResult::addWord(const string& word) {
    if (!word.empty()) {
        word_counts[word]++;        // Увеличиваем счётчик для данного слова
        total_words++;              // Увеличиваем общее количество слов
    }
}

// Получение топ-N самых частотных слов (упорядоченных по убыванию частоты)
vector<pair<string, int>> AnalysisResult::getTopWordsByFrequency(int n) const {
    // Копируем пары (слово, частота) из карты в вектор для сортировки
    vector<pair<string, int>> v(word_counts.begin(), word_counts.end());

    // Сортировка по убыванию частоты (по второму элементу пары)
    sort(v.begin(), v.end(), [](const auto& a, const auto& b) {
        return a.second > b.second;
        });

    // Проверка, чтобы не запрашивать больше слов, чем есть в векторе
    if (n > (int)v.size()) n = (int)v.size();

    // Возвращаем первые n элементов (самые частотные слова)
    return vector<pair<string, int>>(v.begin(), v.begin() + n);
}

// Получение топ-N самых длинных слов (упорядоченных по убыванию длины, затем по алфавиту)
vector<pair<string, int>> AnalysisResult::getTopWordsByLength(int n) const {
    // Копируем пары (слово, частота) из карты в вектор для сортировки
    vector<pair<string, int>> v(word_counts.begin(), word_counts.end());

    // Сортировка: сначала по убыванию длины слова, при равной длине - по алфавиту (возрастание)
    sort(v.begin(), v.end(), [](const auto& a, const auto& b) {
        if (a.first.size() != b.first.size())
            return a.first.size() > b.first.size();  // Сначала сравниваем длины
        return a.first < b.first;                    // При равных длинах - по алфавиту
        });

    // Проверка, чтобы не запрашивать больше слов, чем есть в векторе
    if (n > (int)v.size()) n = (int)v.size();

    // Возвращаем первые n элементов (самые длинные слова)
    return vector<pair<string, int>>(v.begin(), v.begin() + n);
}

// Отображение топ-N самых частотных слов в консоли в табличном формате
void AnalysisResult::displayTopFrequent(int top_n, const string& title) const {
    // Настройка кодировки консоли для корректного отображения русских символов
    SetConsoleOutputCP(1251);
    SetConsoleCP(1251);
    setlocale(LC_ALL, "Russian_Russia.1251");

    // Проверка наличия слов для отображения
    if (word_counts.empty()) {
        cout << "Нет слов для отображения.\n";
        return;
    }

    // Получение топ-N самых частотных слов
    auto v = getTopWordsByFrequency(top_n);

    // Ширины колонок таблицы
    const int colNum = 5;      // Ширина колонки номера
    const int colWord = 32;    // Ширина колонки слова
    const int colCount = 12;   // Ширина колонки количества

    // Вывод заголовка таблицы
    cout << "\n============================================================\n";
    if (!title.empty()) cout << title << " - ";
    cout << "ТОП-" << top_n << " САМЫХ ЧАСТОТНЫХ СЛОВ:\n";
    cout << "============================================================\n";

    // Вывод заголовков колонок
    cout << left << setw(colNum) << "№"
        << left << setw(colWord) << "Слово"
        << right << setw(colCount) << "Количество\n";

    // Разделительная линия
    cout << string(colNum + colWord + colCount, '-') << '\n';

    // Вывод данных: номер, слово, количество вхождений
    for (int i = 0; i < top_n && i < (int)v.size(); ++i) {
        cout << left << setw(colNum) << (i + 1)
            << left << setw(colWord) << v[i].first
            << right << setw(colCount) << v[i].second << '\n';
    }
}

// Отображение топ-N самых длинных слов в консоли в табличном формате
void AnalysisResult::displayTopLongest(int top_n, const string& title) const {
    // Настройка кодировки консоли для корректного отображения русских символов
    SetConsoleOutputCP(1251);
    SetConsoleCP(1251);
    setlocale(LC_ALL, "Russian_Russia.1251");

    // Проверка наличия слов для отображения
    if (word_counts.empty()) {
        cout << "Нет слов для отображения.\n";
        return;
    }

    // Получение топ-N самых длинных слов
    auto v = getTopWordsByLength(top_n);

    // Ширины колонок таблицы
    const int colNum = 5;      // Ширина колонки номера
    const int colWord = 36;    // Ширина колонки слова
    const int colLen = 10;     // Ширина колонки длины слова
    const int colFreq = 12;    // Ширина колонки частоты вхождения

    // Вывод заголовка таблицы
    cout << "\n============================================================\n";
    if (!title.empty()) cout << title << " - ";
    cout << "ТОП-" << top_n << " САМЫХ ДЛИННЫХ СЛОВ:\n";
    cout << "============================================================\n";

    // Вывод заголовков колонок
    cout << left << setw(colNum) << "№"
        << left << setw(colWord) << "Слово"
        << right << setw(colLen) << "Длина"
        << right << setw(colFreq) << "Частота\n";

    // Разделительная линия
    cout << string(colNum + colWord + colLen + colFreq, '-') << '\n';

    // Вывод данных: номер, слово, длина слова, количество вхождений
    for (int i = 0; i < top_n && i < (int)v.size(); ++i) {
        cout << left << setw(colNum) << (i + 1)
            << left << setw(colWord) << v[i].first
            << right << setw(colLen) << (int)v[i].first.size()  // Длина слова
            << right << setw(colFreq) << v[i].second << '\n';   // Частота
    }
}