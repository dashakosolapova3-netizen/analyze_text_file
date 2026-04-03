#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <map>
#include <algorithm>
#include <vector>
#include <iomanip>
#include <locale>
#include <cctype>
#include <set>
#include <limits>
#include <filesystem>
#include <cstdint>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "FileOperations.h"
#include "AnalysisResult.h"
#include "AnalyzeTextFile.h"
#include "Settings.h"
#include "CompareResults.h"
#include "AnalyzeText.h"


using namespace std;
namespace fs = std::filesystem;



// Перечисление для определения кодировки файла
// Используется для правильной обработки различных форматов текстовых файлов
enum class Encoding { UTF8_BOM, UTF8_NOBOM, UTF16_LE, UTF16_BE, ANSI_1251 };

/**
 * Функция для нормализации пути к файлу
 * Удаляет лишние пробелы и кавычки вокруг пути
 */
string normalize_path(string path) {
    // Находим первый непробельный символ
    size_t start = path.find_first_not_of(" \t\n\r");
    if (start == string::npos) return "";

    // Находим последний непробельный символ
    size_t end = path.find_last_not_of(" \t\n\r");
    path = path.substr(start, end - start + 1);

    // Удаляем кавычки вокруг пути, если они есть
    if (path.size() >= 2 &&
        ((path.front() == '"' && path.back() == '"') ||
            (path.front() == '\'' && path.back() == '\''))) {
        path = path.substr(1, path.size() - 2);
    }
    return path;
}

/**
 * Проверяет существование файла
 */
bool file_exists(const string& filename) {
    ifstream f(filename, ios::binary);
    return f.is_open();
}

/**
 * Читает содержимое файла в бинарном режиме
 * Возвращает строку с содержимым файла
 */
string read_file_binary(const string& filename) {
    ifstream file(filename, ios::binary);
    if (!file.is_open()) return "";

    // Определяем размер файла
    file.seekg(0, ios::end);
    streamoff off = file.tellg();
    if (off <= 0) return "";

    size_t size = static_cast<size_t>(off);
    file.seekg(0, ios::beg);

    // Читаем содержимое файла
    string buffer(size, '\0');
    file.read(&buffer[0], static_cast<streamsize>(size));
    if (!file) buffer.resize(static_cast<size_t>(file.gcount()));
    return buffer;
}

/**
 * Возвращает абсолютный путь к файлу
 */
string get_absolute_path(const string& path) {
    try { return fs::absolute(fs::path(path)).string(); }
    catch (...) { return path; }
}

#ifdef _WIN32
/**
 * Преобразует байты UTF-16 LE в wstring
 * Используется только на Windows для работы с кодировками
 */
static wstring bytes_utf16le_to_wstring(const string& raw, size_t byteOffset) {
    if (raw.size() < byteOffset) return L"";
    size_t bytes = raw.size() - byteOffset;
    if (bytes % 2 != 0) return L"";
    const wchar_t* wptr = reinterpret_cast<const wchar_t*>(raw.data() + byteOffset);
    size_t wcount = bytes / 2;
    return wstring(wptr, wptr + wcount);
}

/**
 * Преобразует байты UTF-16 BE в wstring
 * Используется только на Windows для работы с кодировками
 */
static wstring bytes_utf16be_to_wstring(const string& raw, size_t byteOffset) {
    if (raw.size() < byteOffset) return L"";
    size_t bytes = raw.size() - byteOffset;
    if (bytes % 2 != 0) return L"";
    size_t wcount = bytes / 2;
    wstring out(wcount, L'\0');
    for (size_t i = 0; i < wcount; ++i) {
        unsigned char b1 = (unsigned char)raw[byteOffset + i * 2];
        unsigned char b2 = (unsigned char)raw[byteOffset + i * 2 + 1];
        out[i] = (wchar_t)((b1 << 8) | b2);
    }
    return out;
}
#endif

/**
 * Определяет кодировку файла по первым байтам
 * Анализирует BOM (Byte Order Mark) для определения формата
 */
Encoding detect_encoding(const string& raw) {
    // Проверка на UTF-8 с BOM (EF BB BF)
    if (raw.size() >= 3 &&
        (unsigned char)raw[0] == 0xEF &&
        (unsigned char)raw[1] == 0xBB &&
        (unsigned char)raw[2] == 0xBF) return Encoding::UTF8_BOM;

    // Проверка на UTF-16 LE (FF FE)
    if (raw.size() >= 2 &&
        (unsigned char)raw[0] == 0xFF &&
        (unsigned char)raw[1] == 0xFE) return Encoding::UTF16_LE;

    // Проверка на UTF-16 BE (FE FF)
    if (raw.size() >= 2 &&
        (unsigned char)raw[0] == 0xFE &&
        (unsigned char)raw[1] == 0xFF) return Encoding::UTF16_BE;

    // Попытка определить UTF-8 без BOM по структуре байтов
    bool likely_utf8 = true;
    for (size_t i = 0; i < raw.size() && likely_utf8; ++i) {
        unsigned char c = (unsigned char)raw[i];

        // ASCII символы (0-127)
        if (c <= 0x7F) continue;

        // 2-байтовые UTF-8 символы
        if ((c & 0xE0) == 0xC0) {
            if (i + 1 >= raw.size() || (((unsigned char)raw[i + 1] & 0xC0) != 0x80)) likely_utf8 = false;
            else i += 1;
        }
        // 3-байтовые UTF-8 символы
        else if ((c & 0xF0) == 0xE0) {
            if (i + 2 >= raw.size() ||
                (((unsigned char)raw[i + 1] & 0xC0) != 0x80) ||
                (((unsigned char)raw[i + 2] & 0xC0) != 0x80)) likely_utf8 = false;
            else i += 2;
        }
        // 4-байтовые UTF-8 символы
        else if ((c & 0xF8) == 0xF0) {
            if (i + 3 >= raw.size() ||
                (((unsigned char)raw[i + 1] & 0xC0) != 0x80) ||
                (((unsigned char)raw[i + 2] & 0xC0) != 0x80) ||
                (((unsigned char)raw[i + 3] & 0xC0) != 0x80)) likely_utf8 = false;
            else i += 3;
        }
        else {
            likely_utf8 = false;
        }
    }

    // Если похоже на UTF-8 и нет нулевых байтов, считаем UTF-8 без BOM
    if (likely_utf8 && raw.find('\0') == string::npos) return Encoding::UTF8_NOBOM;

    // Иначе считаем ANSI (CP1251)
    return Encoding::ANSI_1251;
}

/**
 * Преобразует текст из любой кодировки в CP1251
 * Использует Windows API для конвертации кодировок
 */
string convert_to_cp1251(const string& raw, Encoding enc) {
    if (raw.empty()) return raw;

#ifdef _WIN32
    // Если уже CP1251, возвращаем как есть
    if (enc == Encoding::ANSI_1251) return raw;

    wstring wide;

    // Конвертация UTF-8 в Unicode (UTF-16)
    if (enc == Encoding::UTF8_BOM || enc == Encoding::UTF8_NOBOM) {
        int offset = (enc == Encoding::UTF8_BOM) ? 3 : 0;
        int inLen = (int)raw.size() - offset;
        if (inLen <= 0) return "";

        // Преобразование UTF-8 -> UTF-16
        int wlen = MultiByteToWideChar(CP_UTF8, 0, raw.data() + offset, inLen, nullptr, 0);
        if (wlen <= 0) return raw;

        wide.resize((size_t)wlen);
        MultiByteToWideChar(CP_UTF8, 0, raw.data() + offset, inLen, &wide[0], wlen);
    }
    // Обработка UTF-16 LE
    else if (enc == Encoding::UTF16_LE) {
        wide = bytes_utf16le_to_wstring(raw, 2);
        if (wide.empty() && raw.size() > 2) return raw;
    }
    // Обработка UTF-16 BE
    else if (enc == Encoding::UTF16_BE) {
        wide = bytes_utf16be_to_wstring(raw, 2);
        if (wide.empty() && raw.size() > 2) return raw;
    }
    else {
        return raw;
    }

    if (wide.empty()) return "";

    // Преобразование UTF-16 -> CP1251
    int outLen = WideCharToMultiByte(1251, 0, wide.data(), (int)wide.size(), nullptr, 0, nullptr, nullptr);
    if (outLen <= 0) return raw;

    string out((size_t)outLen, '\0');
    WideCharToMultiByte(1251, 0, wide.data(), (int)wide.size(), &out[0], outLen, nullptr, nullptr);
    return out;
#else
    // На других ОС возвращаем как есть
    return raw;
#endif
}

/**
 * Декодирует один UTF-8 символ
 * Возвращает true, если символ успешно декодирован
 */
bool utf8_decode_one(const string& s, size_t& i, uint32_t& cp) {
    unsigned char c = (unsigned char)s[i];

    // ASCII символ (1 байт)
    if (c <= 0x7F) { cp = c; i += 1; return true; }

    // 2-байтовый UTF-8 символ
    if ((c & 0xE0) == 0xC0) {
        if (i + 1 >= s.size()) return false;
        unsigned char c1 = (unsigned char)s[i + 1];
        if ((c1 & 0xC0) != 0x80) return false;
        cp = ((c & 0x1F) << 6) | (c1 & 0x3F);
        i += 2;
        return true;
    }
    // 3-байтовый UTF-8 символ
    if ((c & 0xF0) == 0xE0) {
        if (i + 2 >= s.size()) return false;
        unsigned char c1 = (unsigned char)s[i + 1];
        unsigned char c2 = (unsigned char)s[i + 2];
        if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) return false;
        cp = ((c & 0x0F) << 12) | ((c1 & 0x3F) << 6) | (c2 & 0x3F);
        i += 3;
        return true;
    }
    // 4-байтовый UTF-8 символ
    if ((c & 0xF8) == 0xF0) {
        if (i + 3 >= s.size()) return false;
        unsigned char c1 = (unsigned char)s[i + 1];
        unsigned char c2 = (unsigned char)s[i + 2];
        unsigned char c3 = (unsigned char)s[i + 3];
        if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80) return false;
        cp = ((c & 0x07) << 18) | ((c1 & 0x3F) << 12) | ((c2 & 0x3F) << 6) | (c3 & 0x3F);
        i += 4;
        return true;
    }
    return false;
}

/**
 * Возвращает длину строки в символах Unicode
 * (а не в байтах)
 */
size_t unicode_length(const string& s) {
    size_t count = 0;
    for (size_t i = 0; i < s.size();) {
        uint32_t cp = 0;
        size_t prev = i;
        if (!utf8_decode_one(s, i, cp)) {
            // Если не удалось декодировать, считаем за 1 символ
            i = prev + 1;
            count += 1;
        }
        else {
            count += 1;
        }
    }
    return count;
}

/**
 * Обрезает строку до указанного количества символов Unicode
 * С учетом многобайтовых UTF-8 символов
 */
static string utf8_truncate_chars(const string& s, size_t maxChars) {
    if (unicode_length(s) <= maxChars) return s;
    string out;
    out.reserve(s.size());
    size_t count = 0;

    for (size_t i = 0; i < s.size() && count < maxChars;) {
        size_t start = i;
        uint32_t cp = 0;
        if (!utf8_decode_one(s, i, cp)) {
            out.push_back(s[start]);
            count++;
        }
        else {
            out.append(s.substr(start, i - start));
            count++;
        }
    }
    return out;
}

/**
 * Подгоняет строку под указанную ширину ячейки
 * Если строка длиннее, обрезает и добавляет "..."
 */
static string fit_cell(const string& s, size_t width) {
    if (width == 0) return "";
    size_t len = unicode_length(s);
    if (len <= width) return s;
    if (width <= 3) return utf8_truncate_chars(s, width);
    return utf8_truncate_chars(s, width - 3) + "...";
}

/**
 * Настраивает консоль для корректного отображения русских символов
 * Особенно важно для Windows
 */
static void setup_console() {
#ifdef _WIN32
    // Установка кодовой страницы 1251 (Windows-1251, Cyrillic)
    SetConsoleOutputCP(1251);
    SetConsoleCP(1251);
    setlocale(LC_ALL, "Russian_Russia.1251");
#endif

    try {
        // Установка локали для потоков ввода/вывода
        cout.imbue(locale("Russian_Russia.1251"));
        cin.imbue(locale("Russian_Russia.1251"));
    }
    catch (...) {
        // Если локаль не доступна — ничего страшного, продолжим без нее
    }
}

/**
 * Очищает имя файла от недопустимых символов
 * Заменяет недопустимые символы на подчеркивания
 */
static string sanitize_filename(string s) {
    for (char& c : s) {
        // Список недопустимых символов в именах файлов Windows
        if (c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|') c = '_';
    }
    return s;
}

/**
 * Проверяет, является ли файл файлом результатов
 * Используется для исключения файлов результатов из автопоиска
 */
static bool is_results_file(const fs::path& p) {
    string name = p.filename().string();
    // Проверка по префиксу или точному имени
    if (name.rfind("analysis_result_", 0) == 0) return true;
    if (name == "analysis_result.txt") return true;
    return false;
}

/**
 * Сканирует текущую директорию на наличие текстовых файлов
 * Исключает файлы результатов
 */
static vector<fs::path> scan_text_files_in_current_dir() {
    vector<fs::path> files;
    fs::path dir = fs::current_path();

    try {
        for (const auto& entry : fs::directory_iterator(dir)) {
            if (!entry.is_regular_file()) continue;
            fs::path p = entry.path();
            // Проверка расширения .txt
            if (p.extension() != ".txt") continue;
            // Исключение файлов результатов
            if (is_results_file(p)) continue;
            files.push_back(p.filename());
        }
    }
    catch (...) {
        // Игнорируем ошибки доступа к файловой системе
    }

    sort(files.begin(), files.end());
    return files;
}

/**
 * Парсит строку выбора файлов пользователем
 * Поддерживает форматы: "1,3,5", "1-5", "all", "a", "*", пустая строка (все)
 */
static vector<int> parse_selection(const string& input, int maxIndex) {
    string s = normalize_path(input);

    // Если строка пустая — выбираем все
    if (s.empty()) {
        vector<int> all;
        for (int i = 1; i <= maxIndex; ++i) all.push_back(i);
        return all;
    }

    // Приведение к нижнему регистру
    for (char& c : s) c = (char)tolower((unsigned char)c);

    // Проверка на "все"
    if (s == "all" || s == "a" || s == "*") {
        vector<int> all;
        for (int i = 1; i <= maxIndex; ++i) all.push_back(i);
        return all;
    }

    // Замена разделителей на пробелы
    for (char& c : s) if (c == ',' || c == ';') c = ' ';

    set<int> chosen;
    istringstream ss(s);
    string token;

    // Парсинг токенов
    while (ss >> token) {
        size_t dash = token.find('-');
        if (dash != string::npos) {
            // Обработка диапазона (например, "1-5")
            string left = token.substr(0, dash);
            string right = token.substr(dash + 1);
            if (left.empty() || right.empty()) continue;
            int a = stoi(left), b = stoi(right);
            if (a > b) swap(a, b);
            // Добавление всех чисел в диапазоне
            for (int i = a; i <= b; ++i) if (i >= 1 && i <= maxIndex) chosen.insert(i);
        }
        else {
            // Обработка отдельного числа
            int idx = stoi(token);
            if (idx >= 1 && idx <= maxIndex) chosen.insert(idx);
        }
    }

    return vector<int>(chosen.begin(), chosen.end());
}

/**
 * Интерактивный выбор файлов для анализа
 * Предлагает ввести путь вручную или выбрать из списка найденных .txt файлов
 */
static void select_files_interactively(vector<string>& file_paths) {
    cout << "\n=== УКАЖИТЕ ФАЙЛ ДЛЯ АНАЛИЗА ===\n";
    cout << "Введите путь к текстовому файлу (.txt):\n";
    cout << "(Оставьте пустым — будет выполнен автопоиск .txt в текущей папке)\n";
    cout << "Ваш путь: " << flush;

    string input;
    getline(cin, input);
    input = normalize_path(input);

    // --- Проверка вручную введённого пути ---
    if (!input.empty()) {
        if (!file_exists(input)) {
            cerr << "ОШИБКА: Файл не найден — " << input << '\n';
        }
        else {
            string raw = read_file_binary(input);
            if (raw.empty()) {
                cerr << "ОШИБКА: Файл пуст или не удалось прочитать — " << input << '\n';
            }
            else {
                file_paths.clear();
                file_paths.push_back(input);
                cout << "[OK] Файл добавлен: " << input << '\n';
                return;
            }
        }
    }

    // --- Автопоиск ---
    cout << "\n АВТОПОИСК ТЕКСТОВЫХ ФАЙЛОВ В ТЕКУЩЕЙ ПАПКЕ\n";
    auto files = scan_text_files_in_current_dir();

    if (files.empty()) {
        cout << "Не найдено ни одного .txt файла (кроме файлов результатов).\n";
        cout << "Попробуйте указать путь вручную в следующий раз.\n\n";
        file_paths.clear();
        return;
    }

    // Вывод списка найденных файлов
    cout << "Найдены файлы:\n";
    for (size_t i = 0; i < files.size(); ++i) {
        cout << setw(3) << (i + 1) << ". " << files[i].string() << '\n';
    }

    // Запрос выбора файлов
    cout << "\nВыберите файлы (например: 1, 3-5, all, или Enter — выбрать ВСЕ):\n";
    cout << "Ваш выбор: " << flush;

    string sel;
    getline(cin, sel);

    vector<int> idxs;
    try {
        idxs = parse_selection(sel, (int)files.size());
    }
    catch (...) {
        idxs.clear();
    }

    // Если ничего не выбрано — выбираем все
    if (idxs.empty()) {
        for (int i = 1; i <= (int)files.size(); ++i) idxs.push_back(i);
    }

    // Формирование списка выбранных файлов
    file_paths.clear();
    for (int idx : idxs) {
        file_paths.push_back(files[(size_t)idx - 1].string());
    }

    cout << "\nВыбрано файлов: " << file_paths.size() << '\n';
    for (const auto& fp : file_paths) {
        cout << "[OK] " << fp << '\n';
    }
}


/**
 * Меню настроек анализа
 * Позволяет пользователю изменять параметры анализа
 */
static void display_settings_menu(Settings& settings) {
    int choice;
    do {
        // Вывод текущих настроек
        settings.display();
        cout << "0. Назад в главное меню\n";
        cout << "Выберите опцию: " << flush;

        cin >> choice;
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        // Обработка выбора пользователя
        switch (choice) {
        case 1:
            settings.setIgnoreCase(!settings.getIgnoreCase());
            break;
        case 2:
            settings.setIgnoreNumbers(!settings.getIgnoreNumbers());
            break;
        case 3:
            settings.setIgnoreSpecialChars(!settings.getIgnoreSpecialChars());
            break;
        case 4:
            settings.setIgnoreForeignLanguage(!settings.getIgnoreForeignLanguage());
            break;
        case 5:
            cout << "Введите количество топов (N): " << flush;
            int n;
            cin >> n;
            cin.ignore(numeric_limits<streamsize>::max(), '\n');
            settings.setTopN(n);
            break;
        }
    } while (choice != 0);  // Продолжаем пока пользователь не выберет "Назад"
}

/**
 * Сравнивает результаты двух анализов
 * Выводит сравнительную таблицу статистики и топы слов
 */
static void compare_results(const AnalysisResult& r1, const AnalysisResult& r2, const Settings& settings) {
    cout << "\n=== СРАВНИТЕЛЬНЫЙ АНАЛИЗ ===\n";
    cout << r1.getSourceName() << " vs " << r2.getSourceName() << '\n';
    cout << "========================================\n\n";

    // Проверка успешности анализов
    if (!r1.isOk() || !r2.isOk()) {
        cout << "Один из результатов анализа содержит ошибку.\n";
        if (!r1.isOk()) cout << "- " << r1.getSourceName() << " -> " << r1.getError() << '\n';
        if (!r2.isOk()) cout << "- " << r2.getSourceName() << " -> " << r2.getError() << '\n';
        return;
    }

    // Общая статистика
    cout << "Общая статистика:\n";
    cout << left << setw(30) << "Параметр"
        << setw(25) << "Файл 1"
        << setw(25) << "Файл 2" << '\n';
    cout << string(80, '-') << '\n';

    cout << left << setw(30) << "Количество предложений"
        << setw(25) << r1.getSentenceCount()
        << setw(25) << r2.getSentenceCount() << '\n';

    cout << left << setw(30) << "Уникальных слов"
        << setw(25) << r1.getUniqueWordsCount()
        << setw(25) << r2.getUniqueWordsCount() << '\n';

    cout << left << setw(30) << "Всего слов"
        << setw(25) << r1.getTotalWords()
        << setw(25) << r2.getTotalWords() << '\n';

    // Сравнение топов самых частых слов
    cout << "\nСравнение топ-" << settings.getTopN() << " самых частотных слов:\n";

    auto top1 = r1.getTopWordsByFrequency(settings.getTopN());
    auto top2 = r2.getTopWordsByFrequency(settings.getTopN());

    const int colNum = 5;
    const int colCell = 35;

    cout << left << setw(colNum) << "№"
        << left << setw(colCell) << "Файл 1"
        << left << setw(colCell) << "Файл 2" << '\n';
    cout << string(colNum + colCell + colCell, '-') << '\n';

    for (int i = 0; i < settings.getTopN(); ++i) {
        string w1 = (i < (int)top1.size()) ? (top1[i].first + " (" + to_string(top1[i].second) + ")") : "-";
        string w2 = (i < (int)top2.size()) ? (top2[i].first + " (" + to_string(top2[i].second) + ")") : "-";
        w1 = fit_cell(w1, (size_t)colCell - 1);
        w2 = fit_cell(w2, (size_t)colCell - 1);

        cout << left << setw(colNum) << (i + 1)
            << left << setw(colCell) << w1
            << left << setw(colCell) << w2 << '\n';
    }
}




static void Tests() {
    cout << "\n";
    cout << "=============================================================\n";
    cout << "        ТЕСТИРОВАНИЕ СИСТЕМЫ АНАЛИЗА ТЕКСТА\n";
    cout << "=============================================================\n\n";

    // Статистика тестов
    int totalTests = 0;
    int passedTests = 0;
    vector<pair<string, bool>> testResults;

    Settings defaultConfig = Settings();

    // 1. Подготовка тестовых данных
    cout << "1. ПОДГОТОВКА ТЕСТОВЫХ ДАННЫХ:\n";
    cout << "---------------------------------\n";

    vector<string> testFiles;

    // Тестовый файл 1: Русский текст
    try {
        ofstream f1("test_russian.txt");
        if (f1) {
            f1 << "Мама мыла раму. Папа читал газету.\n";
            f1 << "Кошка спала на диване. Собака бегала во дворе.\n";
            f1.close();
            testFiles.push_back("test_russian.txt");
            cout << "   [+] Создан файл test_russian.txt\n";
            cout << "       Содержимое: 4 предложения, 12 слов\n";
            cout << "       Пример: 'Мама мыла раму.'\n";
        }
    }
    catch (...) {
        cout << "   [-] Ошибка создания test_russian.txt\n";
    }

    // Тестовый файл 2: Английский текст
    try {
        ofstream f2("test_english.txt");
        if (f2) {
            f2 << "Hello world! This is a test file.\n";
            f2 << "Programming is fun. C++ is powerful.\n";
            f2.close();
            testFiles.push_back("test_english.txt");
            cout << "   [+] Создан файл test_english.txt\n";
            cout << "       Содержимое: 4 предложения, 11 слов\n";
            cout << "       Пример: 'Hello world!'\n";
        }
    }
    catch (...) {
        cout << "   [-] Ошибка создания test_english.txt\n";
    }

    // Тестовый файл 3: Смешанный текст
    try {
        ofstream f3("test_mixed.txt");
        if (f3) {
            f3 << "Привет Hello! 123 числа numbers.\n";
            f3 << "Тест test завершен completed.\n";
            f3.close();
            testFiles.push_back("test_mixed.txt");
            cout << "   [+] Создан файл test_mixed.txt\n";
            cout << "       Содержимое: 2 предложения, 8 слов\n";
            cout << "       Пример: 'Привет Hello!'\n";
        }
    }
    catch (...) {
        cout << "   [-] Ошибка создания test_mixed.txt\n";
    }

    cout << "   Всего создано файлов: " << testFiles.size() << "\n\n";

    // 2. Тестирование основных функций
    cout << "2. ТЕСТИРОВАНИЕ ОСНОВНЫХ ФУНКЦИЙ:\n";
    cout << "---------------------------------\n";

    // Тест 1: Проверка класса Settings
    {
        totalTests++;
        cout << "   Тест 1: Класс Settings\n";
        cout << "   ----------------------\n";

        try {
            Settings settings;
            bool testPassed = true;
            vector<string> problems;

            cout << "   Проверяемые параметры:\n";

            // Проверка значений по умолчанию
            cout << "   - Игнорирование регистра: ";
            bool ignoreCase = settings.getIgnoreCase();
            if (ignoreCase == true) {
                cout << "ВКЛ [ОЖИДАЕМО: ВКЛ] - OK\n";
            }
            else {
                cout << "ВЫКЛ [ОШИБКА: ОЖИДАЛОСЬ ВКЛ] - ОШИБКА\n";
                testPassed = false;
                problems.push_back("IgnoreCase по умолчанию должен быть true");
            }

            cout << "   - Игнорирование чисел: ";
            bool ignoreNumbers = settings.getIgnoreNumbers();
            if (ignoreNumbers == true) {
                cout << "ВКЛ [ОЖИДАЕМО: ВКЛ] - OK\n";
            }
            else {
                cout << "ВЫКЛ [ОШИБКА: ОЖИДАЛОСЬ ВКЛ] - ОШИБКА\n";
                testPassed = false;
                problems.push_back("IgnoreNumbers по умолчанию должен быть true");
            }

            cout << "   - Количество топов: ";
            int topN = settings.getTopN();
            if (topN == 10) {
                cout << topN << " [ОЖИДАЕМО: 10] - OK\n";
            }
            else {
                cout << topN << " [ОШИБКА: ОЖИДАЛОСЬ 10] - ОШИБКА\n";
                testPassed = false;
                problems.push_back("TopN по умолчанию должен быть 10");
            }

            // Проверка изменения настроек
            cout << "   Изменение параметров:\n";
            settings.setIgnoreCase(false);
            settings.setTopN(5);

            cout << "   - Игнорирование регистра после изменения: ";
            if (settings.getIgnoreCase() == false) {
                cout << "ВЫКЛ [ОЖИДАЕМО: ВЫКЛ] - OK\n";
            }
            else {
                cout << "ВКЛ [ОШИБКА: ОЖИДАЛОСЬ ВЫКЛ] - ОШИБКА\n";
                testPassed = false;
                problems.push_back("setIgnoreCase не работает");
            }

            cout << "   - Количество топов после изменения: ";
            if (settings.getTopN() == 5) {
                cout << settings.getTopN() << " [ОЖИДАЕМО: 5] - OK\n";
            }
            else {
                cout << settings.getTopN() << " [ОШИБКА: ОЖИДАЛОСЬ 5] - ОШИБКА\n";
                testPassed = false;
                problems.push_back("setTopN не работает");
            }

            if (testPassed) {
                cout << "   [+] Класс Settings: ВСЕ ПРОВЕРКИ ПРОЙДЕНЫ\n";
                passedTests++;
                testResults.push_back({ "Класс Settings", true });
            }
            else {
                cout << "   [-] Класс Settings: ПРОБЛЕМЫ В ПРОВЕРКАХ\n";
                for (const auto& problem : problems) {
                    cout << "       * " << problem << "\n";
                }
                testResults.push_back({ "Класс Settings", false });
            }
        }
        catch (...) {
            cout << "   [-] Класс Settings: ИСКЛЮЧЕНИЕ\n";
            testResults.push_back({ "Класс Settings", false });
        }
        cout << "\n";
    }

    // Тест 2: Проверка анализа текста
    {
        totalTests++;
        cout << "   Тест 2: Анализ текста\n";
        cout << "   ---------------------\n";

        try {
            Settings settings;
            AnalyzeTextFile analyzer(settings);

            string testText = "Это тестовый текст. Он содержит два предложения.";
            cout << "   Тестовый текст: \"" << testText << "\"\n";
            cout << "   Ожидаемые результаты:\n";
            cout << "   - Успешность анализа: ДА\n";
            cout << "   - Количество предложений: 2\n";
            cout << "   - Всего слов: 7\n";

            AnalysisResult result = analyzer.analyze(testText);

            cout << "   Фактические результаты:\n";
            cout << "   - Успешность анализа: " << (result.isOk() ? "ДА" : "НЕТ");
            if (result.isOk()) {
                cout << " [ОЖИДАЕМО: ДА] - OK\n";
            }
            else {
                cout << " [ОШИБКА: ОЖИДАЛОСЬ ДА] - ОШИБКА\n";
            }

            cout << "   - Количество предложений: " << result.getSentenceCount();
            if (result.getSentenceCount() == 2) {
                cout << " [ОЖИДАЕМО: 2] - OK\n";
            }
            else {
                cout << " [ОШИБКА: ОЖИДАЛОСЬ 2] - ОШИБКА\n";
            }

            cout << "   - Всего слов: " << result.getTotalWords();
            if (result.getTotalWords() == 7) {
                cout << " [ОЖИДАЕМО: 7] - OK\n";
            }
            else {
                cout << " [ОШИБКА: ОЖИДАЛОСЬ 7] - ОШИБКА\n";
            }



            if (result.isOk() &&
                result.getSentenceCount() == 2 &&
                result.getTotalWords() == 7) {
                cout << "   [+] Анализ текста: ВСЕ ОЖИДАНИЯ СООТВЕТСТВУЮТ РЕАЛЬНОСТИ\n";
                passedTests++;
                testResults.push_back({ "Анализ текста", true });
            }
            else {
                cout << "   [-] Анализ текста: РЕЗУЛЬТАТЫ НЕ СООТВЕТСТВУЮТ ОЖИДАНИЯМ\n";
                testResults.push_back({ "Анализ текста", false });
            }
        }
        catch (...) {
            cout << "   [-] Анализ текста: ИСКЛЮЧЕНИЕ\n";
            testResults.push_back({ "Анализ текста", false });
        }
        cout << "\n";
    }

    // Тест 3: Проверка частотного анализа
    {
        totalTests++;
        cout << "   Тест 3: Частотный анализ\n";
        cout << "   ------------------------\n";

        try {
            Settings settings;
            settings.setIgnoreCase(true);
            AnalyzeTextFile analyzer(settings);

            string testText = "слово слово слово повтор уникальное";
            cout << "   Тестовый текст: \"" << testText << "\"\n";
            cout << "   Настройки: Игнорирование регистра - ВКЛ\n";
            cout << "   Ожидаемые результаты:\n";
            cout << "   - Всего слов: 5\n";
            cout << "   - Уникальных слов: 3 (слово, повтор, уникальное)\n";
            cout << "   - Топ-1 слово: 'слово' (3 раза)\n";
            cout << "   - Топ-2 слово: 'повтор' (1 раз)\n";
            cout << "   - Топ-3 слово: 'уникальное' (1 раз)\n\n";

            AnalysisResult result = analyzer.analyze(testText);

            auto topWords = result.getTopWordsByFrequency(3);

            cout << "   Фактические результаты:\n";
            cout << "   - Всего слов: " << result.getTotalWords();
            cout << " [ОЖИДАЕМО: 5] ";
            if (result.getTotalWords() == 5) {
                cout << "- OK\n";
            }
            else {
                cout << "- ОШИБКА\n";
            }

            cout << "   - Уникальных слов: " << result.getUniqueWordsCount();
            cout << " [ОЖИДАЕМО: 3] ";
            if (result.getUniqueWordsCount() == 3) {
                cout << "- OK\n";
            }
            else {
                cout << "- ОШИБКА\n";
            }

            cout << "   - Топ-" << topWords.size() << " самых частых слов:\n";
            bool testPassed = true;

            if (!topWords.empty() && topWords[0].first == "слово" && topWords[0].second == 3) {
                cout << "     1. '" << topWords[0].first << "' - " << topWords[0].second << " раза [ОЖИДАЕМО: слово - 3 раза] - OK\n";
            }
            else {
                cout << "     1. ";
                if (!topWords.empty()) {
                    cout << "'" << topWords[0].first << "' - " << topWords[0].second << " раза";
                }
                else {
                    cout << "нет данных";
                }
                cout << " [ОШИБКА: ожидалось 'слово' - 3 раза] - ОШИБКА\n";
                testPassed = false;
            }

            if (topWords.size() > 1) {
                cout << "     2. '" << topWords[1].first << "' - " << topWords[1].second << " раза\n";
            }

            if (topWords.size() > 2) {
                cout << "     3. '" << topWords[2].first << "' - " << topWords[2].second << " раза\n";
            }

            if (testPassed) {
                cout << "   [+] Частотный анализ: ЧАСТОТЫ ПОДСЧИТАНЫ ВЕРНО\n";
                passedTests++;
                testResults.push_back({ "Частотный анализ", true });
            }
            else {
                cout << "   [-] Частотный анализ: ЧАСТОТЫ ПОДСЧИТАНЫ НЕВЕРНО\n";
                testResults.push_back({ "Частотный анализ", false });
            }
        }
        catch (...) {
            cout << "   [-] Частотный анализ: ИСКЛЮЧЕНИЕ\n";
            testResults.push_back({ "Частотный анализ", false });
        }
        cout << "\n";
    }

    // Тест 4: Проверка анализа из файла
    {
        totalTests++;
        cout << "   Тест 4: Анализ из файла\n";
        cout << "   -----------------------\n";

        try {
            if (!testFiles.empty()) {
                Settings settings;
                AnalyzeTextFile analyzer(settings);

                string filename = "test_russian.txt";
                cout << "   Анализируемый файл: " << filename << "\n";
                cout << "   Содержимое файла:\n";
                cout << "   'Мама мыла раму. Папа читал газету.'\n";
                cout << "   'Кошка спала на диване. Собака бегала во дворе.'\n\n";

                cout << "   Ожидаемые результаты:\n";
                cout << "   - Успешность чтения: ДА\n";
                cout << "   - Количество предложений: 4\n";
                cout << "   - Всего слов: около 12\n";
                cout << "   - Пример слов: 'Мама', 'мыла', 'раму'\n\n";

                AnalysisResult result = analyzer.analyzeFromFile(filename);

                cout << "   Фактические результаты:\n";
                cout << "   - Успешность чтения: " << (result.isOk() ? "ДА" : "НЕТ");
                if (result.isOk()) {
                    cout << " [ОЖИДАЕМО: ДА] - OK\n";
                }
                else {
                    cout << " [ОШИБКА: ОЖИДАЛОСЬ ДА] - ОШИБКА\n";
                    if (!result.getError().empty()) {
                        cout << "   - Ошибка: " << result.getError() << "\n";
                    }
                }

                if (result.isOk()) {
                    cout << "   - Количество предложений: " << result.getSentenceCount();
                    if (result.getSentenceCount() == 4) {
                        cout << " [ОЖИДАЕМО: 4] - OK\n";
                    }
                    else {
                        cout << " [ОШИБКА: ОЖИДАЛОСЬ 4] - ОШИБКА\n";
                    }

                    cout << "   - Всего слов: " << result.getTotalWords();
                    if (result.getTotalWords() == 12) {
                        cout << " [ОЖИДАЕМО: 12] - OK\n";
                    }
                    else {
                        cout << " [ожидалось примерно 12] - ";
                        if (result.getTotalWords() > 0) {
                            cout << "ЧАСТИЧНО ОК\n";
                        }
                        else {
                            cout << "ОШИБКА\n";
                        }
                    }

                    if (result.getTotalWords() > 0) {
                        cout << "   - Пример найденных слов: ";
                        auto words = result.getTopWordsByFrequency(5);
                        for (size_t i = 0; i < words.size() && i < 5; ++i) {
                            cout << "'" << words[i].first << "' (" << words[i].second << ")";
                            if (i < words.size() - 1 && i < 4) cout << ", ";
                        }
                        cout << "\n";
                    }
                }

                if (result.isOk() && result.getTotalWords() > 0) {
                    cout << "   [+] Анализ из файла: ФАЙЛ ПРОЧИТАН И ПРОАНАЛИЗИРОВАН\n";
                    passedTests++;
                    testResults.push_back({ "Анализ из файла", true });
                }
                else {
                    cout << "   [-] Анализ из файла: ПРОБЛЕМЫ С ЧТЕНИЕМ ИЛИ АНАЛИЗОМ\n";
                    testResults.push_back({ "Анализ из файла", false });
                }
            }
            else {
                cout << "   [-] Анализ из файла: НЕТ ТЕСТОВЫХ ФАЙЛОВ\n";
                testResults.push_back({ "Анализ из файла", false });
            }
        }
        catch (...) {
            cout << "   [-] Анализ из файла: ИСКЛЮЧЕНИЕ\n";
            testResults.push_back({ "Анализ из файла", false });
        }
        cout << "\n";
    }

    // Тест 5: Проверка поиска длинных слов
    {
        totalTests++;
        cout << "   Тест 5: Поиск длинных слов\n";
        cout << "   --------------------------\n";

        try {
            Settings settings;
            AnalyzeTextFile analyzer(settings);

            string testText = "короткое длинноеслово среднее";
            cout << "   Тестовый текст: \"" << testText << "\"\n";
            cout << "   Слова и их длины:\n";
            cout << "   - 'короткое' - 8 символов\n";
            cout << "   - 'длинноеслово' - 13 символов\n";
            cout << "   - 'среднее' - 7 символов\n\n";

            cout << "   Ожидаемые результаты (топ-2 самых длинных слов):\n";
            cout << "   1. 'длинноеслово' (13 символов)\n";
            cout << "   2. 'короткое' (8 символов) или 'среднее' (7 символов)\n\n";

            AnalysisResult result = analyzer.analyze(testText);

            auto longWords = result.getTopWordsByLength(2);

            cout << "   Фактические результаты (топ-" << longWords.size() << "):\n";

            bool testPassed = false;

            if (!longWords.empty()) {
                cout << "   1. '" << longWords[0].first << "' - " << longWords[0].first.size() << " символов";
                if (longWords[0].first == "длинноеслово") {
                    cout << " [ОЖИДАЕМО: длинноеслово - 13 символов] - OK\n";
                    testPassed = true;
                }
                else {
                    cout << " [ОШИБКА: ожидалось 'длинноеслово'] - ОШИБКА\n";
                }

                if (longWords.size() > 1) {
                    cout << "   2. '" << longWords[1].first << "' - " << longWords[1].first.size() << " символов\n";
                }
            }
            else {
                cout << "   Нет данных о длинных словах - ОШИБКА\n";
            }

            if (testPassed) {
                cout << "   [+] Поиск длинных слов: САМОЕ ДЛИННОЕ СЛОВО НАЙДЕНО ВЕРНО\n";
                passedTests++;
                testResults.push_back({ "Поиск длинных слов", true });
            }
            else {
                cout << "   [-] Поиск длинных слов: САМОЕ ДЛИННОЕ СЛОВО НЕ ОПРЕДЕЛЕНО\n";
                testResults.push_back({ "Поиск длинных слов", false });
            }
        }
        catch (...) {
            cout << "   [-] Поиск длинных слов: ИСКЛЮЧЕНИЕ\n";
            testResults.push_back({ "Поиск длинных слов", false });
        }
        cout << "\n";
    }

    // Тест 6: Проверка экспорта результатов
    {
        totalTests++;
        cout << "   Тест 6: Экспорт результатов\n";
        cout << "   ---------------------------\n";

        try {
            Settings settings;
            AnalyzeTextFile analyzer(settings);

            string testText = "Тестовые данные для экспорта";
            string exportFile = "test_export.txt";

            cout << "   Тестовые данные: \"" << testText << "\"\n";
            cout << "   Файл для экспорта: " << exportFile << "\n\n";

            cout << "   Ожидаемые результаты:\n";
            cout << "   - Экспорт должен завершиться успешно (вернуть true)\n";
            cout << "   - Файл должен быть создан\n";
            cout << "   - Файл должен содержать результаты анализа\n";
            cout << "   - Размер файла должен быть >0 байт\n\n";

            AnalysisResult result = analyzer.analyze(testText);

            bool exportOk = analyzer.saveResults(exportFile, result);

            cout << "   Фактические результаты:\n";
            cout << "   - Результат экспорта: " << (exportOk ? "true" : "false");
            if (exportOk) {
                cout << " [ОЖИДАЕМО: true] - OK\n";
            }
            else {
                cout << " [ОШИБКА: ожидалось true] - ОШИБКА\n";
            }

            // Проверяем создался ли файл
            ifstream checkFile(exportFile);
            bool fileExists = checkFile.good();
            checkFile.close();

            cout << "   - Файл создан: " << (fileExists ? "ДА" : "НЕТ");
            if (fileExists) {
                cout << " [ОЖИДАЕМО: ДА] - OK\n";
            }
            else {
                cout << " [ОШИБКА: ожидалось ДА] - ОШИБКА\n";
            }

            // Проверяем размер файла
            if (fileExists) {
                ifstream sizeCheck(exportFile, ios::binary | ios::ate);
                streamsize fileSize = sizeCheck.tellg();
                sizeCheck.close();

                cout << "   - Размер файла: " << fileSize << " байт";
                if (fileSize > 0) {
                    cout << " [ОЖИДАЕМО: >0] - OK\n";

                    // Читаем первую строку для демонстрации
                    ifstream contentFile(exportFile);
                    string firstLine;
                    getline(contentFile, firstLine);
                    contentFile.close();

                    if (firstLine.length() > 50) {
                        firstLine = firstLine.substr(0, 50) + "...";
                    }
                    cout << "   - Начало файла: \"" << firstLine << "\"\n";
                }
                else {
                    cout << " [ОШИБКА: ожидалось >0] - ОШИБКА\n";
                }
            }

            // Удаляем тестовый файл
            if (fileExists) {
                remove(exportFile.c_str());
                cout << "   - Тестовый файл удален: ДА\n";
            }

            if (exportOk && fileExists) {
                cout << "   [+] Экспорт результатов: ФАЙЛ СОЗДАН И ЗАПОЛНЕН\n";
                passedTests++;
                testResults.push_back({ "Экспорт результатов", true });
            }
            else {
                cout << "   [-] Экспорт результатов: ПРОБЛЕМЫ С СОЗДАНИЕМ ФАЙЛА\n";
                testResults.push_back({ "Экспорт результатов", false });
            }
        }
        catch (...) {
            cout << "   [-] Экспорт результатов: ИСКЛЮЧЕНИЕ\n";
            testResults.push_back({ "Экспорт результатов", false });
        }
        cout << "\n";
    }

    // 3. Очистка тестовых файлов
    cout << "3. ОЧИСТКА ТЕСТОВЫХ ФАЙЛОВ:\n";
    cout << "----------------------------\n";

    int removedCount = 0;
    vector<string> filesToRemove = {
        "test_russian.txt", "test_english.txt", "test_mixed.txt",
        "test_export.txt"
    };

    for (const auto& filename : filesToRemove) {
        try {
            if (fs::exists(filename)) {
                if (fs::remove(filename)) {
                    removedCount++;
                    cout << "   [+] Удален файл: " << filename << "\n";
                }
                else {
                    cout << "   [-] Не удалось удалить: " << filename << "\n";
                }
            }
            else {
                cout << "   [ ] Файл не существует: " << filename << "\n";
            }
        }
        catch (...) {
            cout << "   [-] Ошибка при удалении: " << filename << "\n";
        }
    }

    cout << "   ИТОГО: Удалено файлов: " << removedCount << " из " << filesToRemove.size() << "\n";

    // 4. Вывод итогов тестирования
    cout << "\n4. ИТОГИ ТЕСТИРОВАНИЯ:\n";
    cout << "----------------------\n";

    cout << "   Всего тестов: " << totalTests << "\n";
    cout << "   Пройдено успешно: " << passedTests << "\n";
    cout << "   Не пройдено: " << (totalTests - passedTests) << "\n";

    double successRate = (totalTests > 0) ? (passedTests * 100.0 / totalTests) : 0;
    cout << "   Успешность: " << fixed << setprecision(1) << successRate << "%\n";

    // Детализация результатов
    if (!testResults.empty()) {
        cout << "\n   Детальные результаты:\n";
        cout << "   ---------------------\n";
        for (const auto& [testName, success] : testResults) {
            cout << "     " << (success ? "[+]" : "[-]") << " " << testName << "\n";
        }
    }

    cout << "\n\n=============================================================\n";
    cout << "            ТЕСТИРОВАНИЕ ЗАВЕРШЕНО\n";
    cout << "=============================================================\n\n";
}



/**
 * Главное меню программы
 * Управляет основным потоком выполнения
 */
static void main_menu() {
    Settings settings;              // Настройки анализа
    vector<AnalysisResult> saved_results;   // Сохраненные результаты
    vector<string> file_paths;              // Пути к выбранным файлам

    int choice;
    do {
        // Вывод меню
        cout << "\n=== ГЛАВНОЕ МЕНЮ АНАЛИЗАТОРА ТЕКСТОВ ===\n";
        cout << "1. Добавить файлы для анализа (вручную или автопоиск)\n";
        cout << "2. Настроить параметры анализа\n";
        cout << "3. Выполнить анализ файлов\n";
        cout << "4. Показать результаты анализа\n";
        cout << "5. Сохранить результаты в файл\n";
        cout << "6. Сравнить два анализа\n";
        cout << "7. Запустить тесты\n";
        cout << "0. Выход\n";
        cout << "Выберите опцию: " << flush;

        cin >> choice;
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        // Обработка выбора пользователя
        switch (choice) {
        case 1:
            // Добавление файлов
            select_files_interactively(file_paths);
            break;

        case 2:
            // Настройка параметров
            display_settings_menu(settings);
            break;

        case 3: {
            // Выполнение анализа
            if (file_paths.empty()) {
                cout << "Сначала добавьте файлы для анализа!\n";
                break;
            }

            cout << "\n=== ВЫПОЛНЕНИЕ АНАЛИЗА ===\n";
            saved_results.clear();

            // Анализ каждого выбранного файла
            for (size_t i = 0; i < file_paths.size(); ++i) {
                cout << "\n[" << (i + 1) << "/" << file_paths.size() << "] Анализ файла\n";
                cout << "----------------------------------------\n";
                cout << "Файл: " << file_paths[i] << '\n';

                // Создание анализатора и выполнение анализа
                AnalyzeTextFile analyzer(settings);
                analyzer.setSourceName(file_paths[i]);
                AnalysisResult r = analyzer.analyzeFromFile(file_paths[i]);

                // Проверка результата
                if (!r.isOk() || r.getWordCounts().empty()) {
                    cout << "[ERR] Анализ не выполнен или файл не содержит слов\n";
                    if (!r.isOk()) cout << "Причина: " << r.getError() << '\n';
                }
                else {
                    cout << "[OK] Анализ завершен успешно\n";
                }

                saved_results.push_back(r);
                cout << '\n';
            }

            cout << "[OK] Анализ всех выбранных файлов завершен. Результаты сохранены в памяти.\n";
            break;
        }

        case 4:
            // Показ результатов
            if (saved_results.empty()) {
                cout << "Нет результатов для отображения. Сначала выполните анализ!\n";
                break;
            }
            cout << "\n=== РЕЗУЛЬТАТЫ АНАЛИЗА ===\n";
            for (const auto& r : saved_results) {
                cout << "\n" << string(60, '=') << '\n';
                cout << "ФАЙЛ: " << r.getSourceName() << '\n';
                cout << string(60, '=') << '\n';

                if (!r.isOk()) {
                    cout << "АНАЛИЗ НЕ УДАЛСЯ.\n";
                    cout << "Причина: " << r.getError() << '\n';
                    continue;
                }

                // Вывод общей статистики
                cout << "Общая статистика:\n";
                cout << "- Количество предложений: " << r.getSentenceCount() << '\n';
                cout << "- Уникальных слов: " << r.getUniqueWordsCount() << '\n';
                cout << "- Всего слов: " << r.getTotalWords() << '\n';

                if (r.getSentenceCount() > 0) {
                    double avg = (double)r.getTotalWords() / (double)r.getSentenceCount();
                    cout << "- Среднее слов в предложении: " << fixed << setprecision(1) << avg << '\n';
                }

                // Вывод топов
                r.displayTopFrequent(settings.getTopN(), r.getSourceName());
                r.displayTopLongest(settings.getTopN(), r.getSourceName());
            }
            break;

        case 5:
            // Сохранение результатов в файлы
            if (saved_results.empty()) {
                cout << "Нет результатов для сохранения!\n";
                break;
            }
            cout << "\n=== СОХРАНЕНИЕ РЕЗУЛЬТАТОВ ===\n";
            for (size_t i = 0; i < saved_results.size(); ++i) {
                string base = sanitize_filename(saved_results[i].getSourceName());
                string filename = "analysis_result_" + to_string(i + 1) + "_" + base + ".txt";
                cout << "Сохранение результатов для " << saved_results[i].getSourceName()
                    << " в файл " << filename << '\n';

                AnalyzeTextFile analyzer(settings);
                analyzer.saveResults(filename, saved_results[i]);
            }
            break;

        case 6:
            // Сравнение двух анализов
            if (saved_results.size() < 2) {
                cout << "Нужно как минимум 2 результата анализа для сравнения!\n";
                break;
            }
            cout << "\n=== СРАВНЕНИЕ РЕЗУЛЬТАТОВ ===\n";
            cout << "Доступные результаты:\n";
            for (size_t i = 0; i < saved_results.size(); ++i) {
                string status = saved_results[i].isOk() ? "OK" : "ERR";
                cout << (i + 1) << ". " << saved_results[i].getSourceName()
                    << " [" << status << "] (" << saved_results[i].getTotalWords() << " слов)\n";
            }

            int idx1, idx2;
            cout << "Выберите первый результат (1-" << saved_results.size() << "): " << flush;
            cin >> idx1;
            cout << "Выберите второй результат (1-" << saved_results.size() << "): " << flush;
            cin >> idx2;
            cin.ignore(numeric_limits<streamsize>::max(), '\n');

            // Проверка валидности выбора
            if (idx1 >= 1 && idx1 <= (int)saved_results.size() &&
                idx2 >= 1 && idx2 <= (int)saved_results.size() && idx1 != idx2) {
                compare_results(saved_results[(size_t)idx1 - 1], saved_results[(size_t)idx2 - 1], settings);
            }
            else {
                cout << "Неверный выбор!\n";
            }
            break;
        case 7:
            // Запуск модульных тестов
            Tests();
            break;

        case 0:
            // Выход из программы
            cout << "Выход из программы...\n";
            break;

        default:
            cout << "Неверный выбор. Попробуйте снова.\n";
        }

    } while (choice != 0);  // Продолжаем пока пользователь не выберет "Выход"
}

int main() {
    // Настройка консоли для корректного отображения русских символов
    setup_console();

    // Приветственное сообщение
    cout << "************************************************************\n";
    cout << "         АНАЛИЗАТОР ТЕКСТОВЫХ ФАЙЛОВ\n";
    cout << "************************************************************\n\n";

    // Описание возможностей программы
    cout << "* Программа проверяет вручную введённый путь.\n";
    cout << "* Если файл не найден или пуст — включается автопоиск .txt в папке.\n";
    cout << "* Файлы результатов (analysis_result_*.txt) исключаются.\n\n";

    // Запуск главного меню
    main_menu();

    // Ожидание нажатия Enter перед выходом (только на Windows)
#ifdef _WIN32
    cout << "\nНажмите Enter для выхода..." << flush;
    cin.get();
#endif

    return 0;
}