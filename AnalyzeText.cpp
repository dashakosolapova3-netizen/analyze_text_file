#include "AnalyzeText.h"  
#include <fstream>
#include <iostream>
#include <cctype> 

// Внешние функции для работы с UTF-8
extern bool utf8_decode_one(const std::string& s, size_t& i, uint32_t& cp);
extern size_t unicode_length(const std::string& s);

using namespace std;

// Проверка русской буквы в CP1251
bool AnalyzeText::is_russian_letter_cp1251(unsigned char ch) {
    return (ch >= 0xC0 && ch <= 0xFF) || ch == 0xA8 || ch == 0xB8;
}

// Проверка английской буквы
bool AnalyzeText::is_english_letter_byte(unsigned char ch) {
    return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
}

// Проверка кириллического символа Unicode
bool AnalyzeText::is_cyrillic_letter(uint32_t cp) {
    if ((cp >= 0x0410 && cp <= 0x044F) || cp == 0x0401 || cp == 0x0451) return true;
    if (cp >= 0x0400 && cp <= 0x04FF) return true;
    return false;
}

// Проверка латинского символа Unicode
bool AnalyzeText::is_latin_letter(uint32_t cp) {
    return (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z');
}

// Проверка цифры Unicode
bool AnalyzeText::is_digit_cp(uint32_t cp) {
    return (cp >= '0' && cp <= '9');
}

// Приведение символа к нижнему регистру
uint32_t AnalyzeText::to_lower_basic(uint32_t cp) {
    if (cp >= 'A' && cp <= 'Z') return cp + 32;             // Латинские
    if (cp >= 0x0410 && cp <= 0x042F) return cp + 0x20;     // Кириллические
    if (cp == 0x0401) return 0x0451;                      
    return cp;
}

// Проверка пробельного символа
bool AnalyzeText::is_space_cp(uint32_t cp) {
    return cp == ' ' || cp == '\t' || cp == '\r' || cp == '\n' || cp == '\v' || cp == '\f';
}


// Проверка валидности слова
bool AnalyzeText::isValidWord(const string& word, const Settings& settings) const {
    if (word.empty()) return false;

    // Игнорирование слов, состоящих только из цифр
    if (settings.getIgnoreNumbers()) {
        bool allDigits = true;
        for (char c : word) {
            if (!isdigit((unsigned char)c)) {
                allDigits = false;
                break;
            }
        }
        if (allDigits) return false;
    }
    return true;
}

// Нормализация слова
string AnalyzeText::normalizeWord(const string& rawWord, const Settings& settings) const {
    if (rawWord.empty()) return "";

    string result;
    for (size_t i = 0; i < rawWord.size();) {
        size_t start = i;
        uint32_t cp = 0;
        bool ok = utf8_decode_one(rawWord, i, cp);

        if (!ok) {
            // Обработка не-UTF8 символов
            unsigned char ch = (unsigned char)rawWord[start];
            i = start + 1;

            // Приведение к нижнему регистру для CP1251
            if (settings.getIgnoreCase()) {
                if (ch >= 'A' && ch <= 'Z') ch = (unsigned char)(ch - 'A' + 'a');
                else if (ch >= 0xC0 && ch <= 0xDF) ch = (unsigned char)(ch + 0x20);
                else if (ch == 0xA8) ch = 0xB8; 
            }
            result.push_back((char)ch);
            continue;
        }

        // Приведение к нижнему регистру для Unicode
        if (settings.getIgnoreCase()) {
            cp = to_lower_basic(cp);
        }

        // Кодирование обратно в UTF-8
        char buf[5]{};
        if (cp <= 0x7F) {
            buf[0] = (char)cp; result.append(buf, 1);
        }
        else if (cp <= 0x7FF) {
            buf[0] = (char)(0xC0 | ((cp >> 6) & 0x1F));
            buf[1] = (char)(0x80 | (cp & 0x3F));
            result.append(buf, 2);
        }
        else if (cp <= 0xFFFF) {
            buf[0] = (char)(0xE0 | ((cp >> 12) & 0x0F));
            buf[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
            buf[2] = (char)(0x80 | (cp & 0x3F));
            result.append(buf, 3);
        }
        else {
            buf[0] = (char)(0xF0 | ((cp >> 18) & 0x07));
            buf[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
            buf[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
            buf[3] = (char)(0x80 | (cp & 0x3F));
            result.append(buf, 4);
        }
    }
    return result;
}

// Обработка одного слова
void AnalyzeText::processWord(string& word, AnalysisResult& result) const {
    if (word.empty()) return;

    string normalized = normalizeWord(word, config);
    if (isValidWord(normalized, config)) {
        result.addWord(normalized);  // Добавление в результаты
    }
    word.clear();
}

// Обработка предложения
void AnalyzeText::processSentence(const string& line, AnalysisResult& result) const {
    // Подсчет предложений по знакам препинания
    for (char c : line) {
        if (c == '.' || c == '!' || c == '?') {
            result.incrementSentenceCount();
        }
    }

    string word;
    word.reserve(32);
    bool last_appended_was_alnum = false;

    auto flush_word = [&]() {
        if (!word.empty()) {
            processWord(word, result);
        }
        last_appended_was_alnum = false;
        };

    auto peek_next_is_alnum_utf8 = [&](const string& text, size_t fromIndex) -> bool {
        if (fromIndex >= text.size()) return false;
        size_t j = fromIndex;
        uint32_t cp = 0;
        size_t start = j;

        if (!utf8_decode_one(text, j, cp)) {
            // Обработка не-UTF8
            unsigned char ch = (unsigned char)text[start];
            if (isspace(ch)) return false;
            bool isLetter = is_russian_letter_cp1251(ch) || is_english_letter_byte(ch);
            bool isDigit = (ch >= '0' && ch <= '9');
            if (config.getIgnoreNumbers() && isDigit) return false;
            return isLetter || isDigit;
        }
        else {
            // Обработка UTF-8
            if (is_space_cp(cp)) return false;
            bool letter = is_latin_letter(cp) || is_cyrillic_letter(cp);
            bool digit = is_digit_cp(cp);
            if (config.getIgnoreNumbers() && digit) return false;
            return letter || digit;
        }
        };

    // Цикл обработки строки
    for (size_t i = 0; i < line.size();) {
        size_t start = i;
        uint32_t cp = 0;
        bool ok = utf8_decode_one(line, i, cp);

        if (!ok) {
            // Не UTF-8 символ
            unsigned char ch = (unsigned char)line[start];
            i = start + 1;

            if (ch == 0) continue;

            // Пробельные символы
            if (isspace(ch)) {
                flush_word();
                continue;
            }

            bool isLetter = is_russian_letter_cp1251(ch) || is_english_letter_byte(ch);
            bool isDigit = (ch >= '0' && ch <= '9');

            // Игнорирование цифр
            if (isDigit && config.getIgnoreNumbers()) {
                flush_word();
                continue;
            }

            // Буквы и цифры добавляются в слово
            if (isLetter || isDigit) {
                word.push_back((char)ch);
                last_appended_was_alnum = true;
                continue;
            }

            // Проверка, является ли символ частью слова
            bool next_is_alnum = false;
            if (i < line.size()) {
                unsigned char nxt = (unsigned char)line[i];
                if (!isspace(nxt)) {
                    bool nxtLetter = is_russian_letter_cp1251(nxt) || is_english_letter_byte(nxt);
                    bool nxtDigit = (nxt >= '0' && nxt <= '9');
                    if (config.getIgnoreNumbers() && nxtDigit) nxtDigit = false;
                    next_is_alnum = nxtLetter || nxtDigit;
                }
            }

            bool inside_word = last_appended_was_alnum && next_is_alnum;

            if (!inside_word) flush_word();
            else if (config.getIgnoreSpecialChars()) flush_word();
            else {
                word.push_back((char)ch);
                last_appended_was_alnum = false;
            }
            continue;
        }

        // UTF-8 символы
        if (is_space_cp(cp)) {
            flush_word();
            continue;
        }

        bool letter = is_latin_letter(cp) || is_cyrillic_letter(cp);
        bool digit = is_digit_cp(cp);

        if (digit && config.getIgnoreNumbers()) {
            flush_word();
            continue;
        }

        // Добавление букв и цифр в слово
        if (letter || digit) {
            char buf[5]{};
            if (cp <= 0x7F) buf[0] = (char)cp, word.append(buf, 1);
            else if (cp <= 0x7FF) {
                buf[0] = (char)(0xC0 | ((cp >> 6) & 0x1F));
                buf[1] = (char)(0x80 | (cp & 0x3F));
                word.append(buf, 2);
            }
            else {
                buf[0] = (char)(0xE0 | ((cp >> 12) & 0x0F));
                buf[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
                buf[2] = (char)(0x80 | (cp & 0x3F));
                word.append(buf, 3);
            }
            last_appended_was_alnum = true;
        }
        else {
            flush_word();  // Не буква и не цифра
        }
    }

    flush_word();  // Сброс последнего слова
}


// Конструкторы
AnalyzeText::AnalyzeText() : sourceName("") {}
AnalyzeText::AnalyzeText(const Settings& settings) : config(settings), sourceName("") {}
AnalyzeText::~AnalyzeText() {}

// Геттеры
Settings AnalyzeText::getConfig() const { return config; }
string AnalyzeText::getSourceName() const { return sourceName; }

// Сеттеры
void AnalyzeText::setConfig(const Settings& settings) { config = settings; }
void AnalyzeText::setSourceName(const string& name) { sourceName = name; }

// Очистка данных
void AnalyzeText::clear() {
    sourceName.clear();
}

AnalysisResult AnalyzeText::analyze(const string& text) {
    AnalysisResult result;
    result.setSourceName(sourceName);

    // Разбиение текста на строки и обработка
    istringstream ss(text);
    string line;
    while (getline(ss, line)) {
        processSentence(line, result);
    }

    result.setOk(true);
    return result;
}

bool AnalyzeText::loadResults(const string&) {
    return false;
}

// Сохранение результатов в файл
bool AnalyzeText::saveResults(const string& filename, const AnalysisResult& result) const {
    ofstream file(filename, ios::binary);
    if (!file.is_open()) {
        cerr << "Ошибка: не удалось создать файл " << filename << '\n';
        return false;
    }
    file << "Результаты анализа: " << result.getSourceName() << "\n";
    file << "========================================\n\n";

    // Ошибка анализа
    if (!result.isOk()) {
        file << "АНАЛИЗ НЕ УДАЛСЯ.\n";
        file << "Причина: " << result.getError() << "\n";
        return true;
    }

    // Настройки
    file << "Настройки анализа:\n";
    file << "  - Игнорировать регистр: " << (config.getIgnoreCase() ? "Да" : "Нет") << "\n";
    file << "  - Игнорировать числа: " << (config.getIgnoreNumbers() ? "Да" : "Нет") << "\n";
    file << "  - Игнорировать спецсимволы: " << (config.getIgnoreSpecialChars() ? "Да" : "Нет") << "\n";
    file << "  - Игнорировать иностранные слова: " << (config.getIgnoreForeignLanguage() ? "Да" : "Нет") << "\n";
    file << "  - Количество топов: " << config.getTopN() << "\n\n";

    // Общая статистика
    file << "Общая статистика:\n";
    file << "  - Количество предложений: " << result.getSentenceCount() << "\n";
    file << "  - Уникальных слов: " << result.getUniqueWordsCount() << "\n";
    file << "  - Всего слов: " << result.getTotalWords() << "\n\n";

    // Топ самых частотных слов
    auto freq_vector = result.getTopWordsByFrequency(config.getTopN());
    file << "ТОП-" << config.getTopN() << " самых частотных слов:\n";
    for (int i = 0; i < config.getTopN() && i < (int)freq_vector.size(); ++i) {
        file << i + 1 << ". " << freq_vector[i].first
            << " - " << freq_vector[i].second << "\n";
    }

    // Топ самых длинных слов
    file << "\nТОП-" << config.getTopN() << " самых длинных слов:\n";
    auto len_vector = result.getTopWordsByLength(config.getTopN());
    for (int i = 0; i < config.getTopN() && i < (int)len_vector.size(); ++i) {
        file << i + 1 << ". " << len_vector[i].first
            << " (" << unicode_length(len_vector[i].first) << " символов) - "
            << len_vector[i].second << "\n";
    }

    cout << "Результаты сохранены в файл: " << filename << '\n';
    return true;
}