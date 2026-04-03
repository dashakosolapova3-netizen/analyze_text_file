#ifndef FILE_TEXT_ANALYZER_H
#define FILE_TEXT_ANALYZER_H

#include <string>
#include <map>
#include <vector>

#include "AnalyzeText.h"
#include "Settings.h"
#include "AnalysisResult.h"


class AnalyzeTextFile : public AnalyzeText {
private:
    int sentenceCount;                          // Количество предложений
    std::map<std::string, int> wordFrequency;  // Частотный словарь
    std::map<int, std::vector<std::string>> wordsByLength; // Слова по длине

public:
    // ===== Конструкторы =====
    AnalyzeTextFile();
    AnalyzeTextFile(const Settings& settings);

    // ===== Переопределения =====
    void clear() override;

    // ===== Основной функционал =====
    AnalysisResult analyzeFromFile(const std::string& filepath);

    bool loadFromText(const std::string& filename);
    bool loadFromCSV(const std::string& filename);

    // ===== Сохранение =====
    bool saveAsText(const std::string& filename,
        const AnalysisResult& result) const;
    bool saveAsCSV(const std::string& filename) const;

    // ===== Геттеры =====
    int getSentenceCount() const;
    std::map<std::string, int> getWordFrequency() const;
    int getWordCount() const;

    std::vector<std::pair<std::string, int>>
        getTopWordsByFrequency(int n) const;

    std::vector<std::pair<std::string, int>>
        getTopWordsByLength(int n) const;
};

#endif // FILE_TEXT_ANALYZER_H