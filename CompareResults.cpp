#include "CompareResults.h"    
#include <fstream>            
#include <iomanip>              
#include "AnalyzeTextFile.h"   

using namespace std;

// Конструктор по умолчанию
CompareResults::CompareResults() {}

// Полная очистка всех данных
void CompareResults::clear() {
    analyzers.clear();      
    analyzerNames.clear();   
}

// Очистка только списка анализаторов 
void CompareResults::clearAnalyzers() {
    analyzers.clear();
    analyzerNames.clear();
}

// Добавление анализатора для сравнения
void CompareResults::addAnalyzer(const AnalyzeTextFile& analyzer, const string& name) {
    analyzers.push_back(analyzer);     
    analyzerNames.push_back(name); 
}

// Получение топ-N самых частых слов для каждого анализатора
map<string, vector<pair<string, int>>>
CompareResults::getComparativeTopWordsByFrequency(int n) const {
    map<string, vector<pair<string, int>>> result;
    for (size_t i = 0; i < analyzers.size(); ++i) {
        // Для каждого анализатора получаем его топ-N слов
        result[analyzerNames[i]] = analyzers[i].getTopWordsByFrequency(n);
    }
    return result;
}

// Получение топ-N самых длинных слов для каждого анализатора
map<string, vector<pair<string, int>>>
CompareResults::getComparativeTopWordsByLength(int n) const {
    map<string, vector<pair<string, int>>> result;
    for (size_t i = 0; i < analyzers.size(); ++i) {
        // Для каждого анализатора получаем его топ-N по длине слов
        result[analyzerNames[i]] = analyzers[i].getTopWordsByLength(n);
    }
    return result;
}

// Получение количества предложений для каждого анализатора
vector<int> CompareResults::getSentenceCount() const {
    vector<int> counts;
    for (const auto& analyzer : analyzers) {
        // Собираем статистику по предложениям
        counts.push_back(analyzer.getSentenceCount());
    }
    return counts;
}

// Получение общего количества слов для каждого анализатора
vector<int> CompareResults::getWordCount() const {
    vector<int> counts;
    for (const auto& analyzer : analyzers) {
        // Собираем статистику по словам
        counts.push_back(analyzer.getWordCount());
    }
    return counts;
}

// Получение частотных словарей всех анализаторов
map<string, map<string, int>>
CompareResults::getWordFrequencies() const {
    map<string, map<string, int>> result;
    for (size_t i = 0; i < analyzers.size(); ++i) {
        // Сохраняем частотный словарь каждого анализатора
        result[analyzerNames[i]] = analyzers[i].getWordFrequency();
    }
    return result;
}

// Получение частоты конкретного слова во всех анализаторах
map<string, int>
CompareResults::getWordFrequency(const string& word) const {
    map<string, int> result;
    for (size_t i = 0; i < analyzers.size(); ++i) {
        // Получаем частоту слова в каждом анализаторе
        auto freq = analyzers[i].getWordFrequency();
        auto it = freq.find(word);
        result[analyzerNames[i]] = (it != freq.end()) ? it->second : 0;
    }
    return result;
}

bool CompareResults::loadResults(const string&) {
    return false;  
}

// Сохранение базовой статистики в файл
bool CompareResults::saveResults(const string& filename) const {
    ofstream file(filename);
    if (!file.is_open()) return false;

    // Заголовок отчета
    file << "Результаты сравнительного анализа\n";
    file << "==================================\n\n";

    // Основная статистика по каждому анализатору
    for (size_t i = 0; i < analyzers.size(); ++i) {
        file << "Анализатор: " << analyzerNames[i] << "\n";
        file << "Количество предложений: " << analyzers[i].getSentenceCount() << "\n";
        file << "Всего слов: " << analyzers[i].getWordCount() << "\n";
        file << "Уникальных слов: " << analyzers[i].getWordFrequency().size() << "\n\n";
    }

    file.close();
    return true;
}

// Сохранение полного отчета сравнения
bool CompareResults::saveComparisonReport(const string& filename, int topN) const {
    ofstream file(filename);
    if (!file.is_open()) return false;

    // Заголовок
    file << "Отчет сравнительного анализа\n";
    file << "=============================\n\n";

    // Таблица общей статистики
    file << "Общая статистика:\n";
    file << left << setw(25) << "Анализатор"
        << setw(15) << "Предложений"
        << setw(15) << "Всего слов"
        << setw(15) << "Уникальных" << "\n";
    file << string(70, '-') << "\n";

    // Заполнение таблицы данными
    for (size_t i = 0; i < analyzers.size(); ++i) {
        file << left << setw(25) << analyzerNames[i]
            << setw(15) << analyzers[i].getSentenceCount()
            << setw(15) << analyzers[i].getWordCount()
            << setw(15) << analyzers[i].getWordFrequency().size() << "\n";
    }

    // Секция с топ-словами
    file << "\n\nТоп " << topN << " самых частых слов (сравнение):\n";
    auto topWords = getComparativeTopWordsByFrequency(topN);

    // Вывод топ-слов для каждого анализатора
    for (const auto& analyzerWords : topWords) {
        file << "\n" << analyzerWords.first << ":\n";
        for (size_t i = 0; i < analyzerWords.second.size(); ++i) {
            file << "  " << (i + 1) << ". "
                << analyzerWords.second[i].first
                << " (" << analyzerWords.second[i].second << ")\n";
        }
    }

    file.close();
    return true;
}