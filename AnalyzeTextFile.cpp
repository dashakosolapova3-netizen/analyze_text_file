#include "AnalyzeTextFile.h" 

#include <iostream>  
#include <fstream>    
#include <algorithm> 

using namespace std;

// Внешние функции для работы с файлами и кодировками
enum class Encoding { UTF8_BOM, UTF8_NOBOM, UTF16_LE, UTF16_BE, ANSI_1251 };
extern string normalize_path(string path);
extern bool file_exists(const string& filename);
extern string get_absolute_path(const string& path);
extern string read_file_binary(const string& filename);
extern Encoding detect_encoding(const string& raw);
extern string convert_to_cp1251(const string& raw, Encoding enc);
extern size_t unicode_length(const string& s);

// Конструктор по умолчанию
AnalyzeTextFile::AnalyzeTextFile()
    : AnalyzeText(), sentenceCount(0) {}

// Конструктор с настройками
AnalyzeTextFile::AnalyzeTextFile(const Settings& settings)
    : AnalyzeText(settings), sentenceCount(0) {}

// Очистка внутренних данных
void AnalyzeTextFile::clear() {
    AnalyzeText::clear();        
    sentenceCount = 0;          
    wordFrequency.clear();       
    wordsByLength.clear();       
}


// Основной метод анализа файла
AnalysisResult AnalyzeTextFile::analyzeFromFile(const string& filepath) {
    AnalysisResult result;
    result.setSourceName(filepath);

    // Нормализация пути к файлу
    string normalized = normalize_path(filepath);
    if (normalized.empty()) {
        result.setOk(false);
        result.setError("Пустой путь к файлу");
        return result;
    }

    // Получение абсолютного пути
    string abs_path = get_absolute_path(normalized);
    cout << "Абсолютный путь: " << abs_path << '\n';

    // Проверка существования файла
    if (!file_exists(normalized)) {
        result.setOk(false);
        result.setError("Файл не существует");
        cerr << "ОШИБКА: Файл не существует!\n";
        return result;
    }

    // Чтение файла в бинарном режиме
    string raw = read_file_binary(normalized);
    if (raw.empty()) {
        result.setOk(false);
        result.setError("Файл пустой или не удалось прочитать");
        cerr << "ОШИБКА: Не удалось прочитать файл или файл пустой\n";
        return result;
    }

    cout << "Размер файла: " << raw.size() << " байт\n";

    // Определение кодировки файла
    Encoding enc = detect_encoding(raw);
    string enc_name;

    // Определение имени кодировки
    switch (enc) {
    case Encoding::UTF8_BOM:   enc_name = "UTF-8 (с BOM)"; break;
    case Encoding::UTF8_NOBOM: enc_name = "UTF-8 (без BOM)"; break;
    case Encoding::UTF16_LE:   enc_name = "UTF-16 LE"; break;
    case Encoding::UTF16_BE:   enc_name = "UTF-16 BE"; break;
    default:                   enc_name = "ANSI (CP1251)"; break;
    }

    cout << "Определенная кодировка: " << enc_name << '\n';

    // Конвертация в CP1251 на Windows, иначе оставляем как есть
#ifdef _WIN32
    string text = convert_to_cp1251(raw, enc);
#else
    string text = raw;
#endif

    // Удаление нулевых символов
    text.erase(remove(text.begin(), text.end(), '\0'), text.end());

    result = analyze(text);

    // Вывод статистики
    cout << "Обработано: "
        << result.getSentenceCount() << " предложений, "
        << result.getTotalWords() << " слов, "
        << result.getUniqueWordsCount() << " уникальных слов\n";

    return result;
}

// Загрузка из текстового файла
bool AnalyzeTextFile::loadFromText(const string& filename) {
    ifstream file(filename);
    if (!file.is_open()) return false;

    // Чтение всего содержимого файла
    string content((istreambuf_iterator<char>(file)),
        istreambuf_iterator<char>());
    file.close();

    // Анализ загруженного текста
    AnalysisResult result = analyze(content);
    wordFrequency = result.getWordCounts();
    sentenceCount = result.getSentenceCount();

    // Группировка слов по длине
    wordsByLength.clear();
    for (const auto& pair : wordFrequency) {
        int len = (int)unicode_length(pair.first);
        wordsByLength[len].push_back(pair.first);
    }

    return true;
}

bool AnalyzeTextFile::loadFromCSV(const string& filename) {
    ifstream file(filename);
    if (!file.is_open()) return false;

    string line;
    while (getline(file, line)) {
        // TODO: Реализация парсинга CSV
    }

    file.close();
    return true;
}

// Сохранение в текстовый файл
bool AnalyzeTextFile::saveAsText(const string& filename,
    const AnalysisResult& result) const {
    return saveResults(filename, result);  // Использование родительского метода
}

// Сохранение в CSV формат
bool AnalyzeTextFile::saveAsCSV(const string& filename) const {
    ofstream file(filename);
    if (!file.is_open()) return false;

    // Заголовок CSV
    file << "Word,Frequency,Length\n";

    // Данные в формате CSV
    for (const auto& pair : wordFrequency) {
        int len = (int)unicode_length(pair.first);
        file << pair.first << "," << pair.second << "," << len << "\n";
    }

    file.close();
    return true;
}

//геттеры

// Получение количества предложений
int AnalyzeTextFile::getSentenceCount() const {
    return sentenceCount;
}

// Получение частотного словаря
map<string, int> AnalyzeTextFile::getWordFrequency() const {
    return wordFrequency;
}

// Получение общего количества слов
int AnalyzeTextFile::getWordCount() const {
    int total = 0;
    for (const auto& pair : wordFrequency)
        total += pair.second;
    return total;
}

// Получение топ-N самых частых слов
vector<pair<string, int>>
AnalyzeTextFile::getTopWordsByFrequency(int n) const {
    // Копирование и сортировка по убыванию частоты
    vector<pair<string, int>> v(wordFrequency.begin(), wordFrequency.end());
    sort(v.begin(), v.end(),
        [](const auto& a, const auto& b) {
            return a.second > b.second;
        });

    // Корректировка N, если выборка меньше запрошенного
    if (n > (int)v.size()) n = (int)v.size();
    return vector<pair<string, int>>(v.begin(), v.begin() + n);
}

// Получение топ-N самых длинных слов
vector<pair<string, int>>
AnalyzeTextFile::getTopWordsByLength(int n) const {
    // Копирование и сортировка по длине (убывание), затем по алфавиту
    vector<pair<string, int>> v(wordFrequency.begin(), wordFrequency.end());
    sort(v.begin(), v.end(),
        [](const auto& a, const auto& b) {
            size_t la = unicode_length(a.first);
            size_t lb = unicode_length(b.first);
            if (la != lb) return la > lb;      // Сначала по длине
            return a.first < b.first;          // Затем по алфавиту
        });

    // Корректировка N
    if (n > (int)v.size()) n = (int)v.size();
    return vector<pair<string, int>>(v.begin(), v.begin() + n);
}