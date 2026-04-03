#pragma once
#include <string>
#include <sstream>
#include <cstdint>

#include "Settings.h"
#include "AnalysisResult.h"

using std::string;

// Базовый класс для анализа текста
class AnalyzeText {
protected:
    Settings config;        // Настройки анализа
    string sourceName;      // Имя источника (файла/текста)

    // Вспомогательные методы для работы с символами
    static bool is_russian_letter_cp1251(unsigned char ch);
    static bool is_english_letter_byte(unsigned char ch);
    static bool is_cyrillic_letter(uint32_t cp);
    static bool is_latin_letter(uint32_t cp);
    static bool is_digit_cp(uint32_t cp);
    static uint32_t to_lower_basic(uint32_t cp);
    static bool is_space_cp(uint32_t cp);

    // Методы обработки текста
    bool isValidWord(const string& word, const Settings& settings) const;
    string normalizeWord(const string& rawWord, const Settings& settings) const;
    void processWord(string& word, AnalysisResult& result) const;
    void processSentence(const string& line, AnalysisResult& result) const;

public:
    // Конструкторы и деструктор
    AnalyzeText();
    AnalyzeText(const Settings& settings);
    virtual ~AnalyzeText();

    // Геттеры
    Settings getConfig() const;
    string getSourceName() const;

    // Сеттеры
    void setConfig(const Settings& settings);
    void setSourceName(const string& name);

    // Виртуальные методы
    virtual void clear();
    virtual AnalysisResult analyze(const string& text);
    virtual bool loadResults(const string& filename);
    virtual bool saveResults(const string& filename, const AnalysisResult& result) const;
};