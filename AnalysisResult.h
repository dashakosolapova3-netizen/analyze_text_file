#pragma once

#include <string>
#include <map>
#include <vector>
#include <utility>

//Класс AnalysisResult хранит результаты анализа текста
class AnalysisResult {
private:
    std::map<std::string, int> word_counts;
    int sentence_count;
    int total_words;
    std::string source_name;
    bool ok;
    std::string error;

public:
    AnalysisResult();

    //Геттеры
    const std::map<std::string, int>& getWordCounts() const;
    int getSentenceCount() const;
    int getTotalWords() const;
    std::string getSourceName() const;
    bool isOk() const;
    std::string getError() const;
    int getUniqueWordsCount() const;

    //Cеттеры
    void setSourceName(const std::string& name);
    void setOk(bool value);
    void setError(const std::string& err);

    //Работа с данными
    void clear();
    void incrementSentenceCount();
    void incrementTotalWords();
    void addWord(const std::string& word);

    std::vector<std::pair<std::string, int>> getTopWordsByFrequency(int n) const;
    std::vector<std::pair<std::string, int>> getTopWordsByLength(int n) const;

    void displayTopFrequent(int top_n, const std::string& title = "") const;
    void displayTopLongest(int top_n, const std::string& title = "") const;
};
