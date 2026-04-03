#pragma once  
#include <string>      
#include <vector>      
#include <map>         
#include <utility>     

#include "AnalyzeTextFile.h"
class FileTextAnalyzer;       


class CompareResults {
private:
    std::vector<AnalyzeTextFile> analyzers;    // Коллекция анализаторов для сравнения
    std::vector<std::string> analyzerNames;     // Имена соответствующих анализаторов

public:
    // Конструктор
    CompareResults();

    // Методы управления данными
    void clear();                    // Полная очистка всех данных
    void clearAnalyzers();           // Очистка только списка анализаторов

    // Добавление анализатора для сравнения
    void addAnalyzer(const AnalyzeTextFile& analyzer, const std::string& name);

    // Получение сравнительных данных
    // Топ-N слов по частоте для каждого анализатора
    std::map<std::string, std::vector<std::pair<std::string, int>>>
        getComparativeTopWordsByFrequency(int n) const;

    // Топ-N слов по длине для каждого анализатора
    std::map<std::string, std::vector<std::pair<std::string, int>>>
        getComparativeTopWordsByLength(int n) const;

    // Получение статистики
    std::vector<int> getSentenceCount() const;     // Количество предложений
    std::vector<int> getWordCount() const;         // Общее количество слов

    // Работа с частотными словарями
    std::map<std::string, std::map<std::string, int>> getWordFrequencies() const;
    std::map<std::string, int> getWordFrequency(const std::string& word) const;

    // Файловые операции
    bool loadResults(const std::string& baseFilename);            // Загрузка результатов
    bool saveResults(const std::string& filename) const;          // Сохранение результатов
    bool saveComparisonReport(const std::string& filename,        // Отчет сравнения
        int topN = 10) const;
};