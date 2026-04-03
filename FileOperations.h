#pragma once

#include <string>
#include <vector>
#include <cstdint>

class FileOperations {
public:
public:
    // Проверка существования директории
    static bool directoryExists(const std::string& path);
    // Получение расширения файла (например, ".txt")
    static std::string getFileExtension(const std::string& filename);
    // Получение имени файла без расширения
    static std::string getFileNameWithoutExtension(const std::string& filename);
    // Получение списка файлов в директории с фильтрацией по расширению
    static std::vector<std::string> getFilesInDirectory(
        const std::string& dirPath,
        const std::string& extension = ""  // По умолчанию все файлы
    );
    // Получение размера файла в байтах
    static uintmax_t getFileSize(const std::string& filename);
    // Проверка валидности файла (существует и является обычным файлом)
    static bool isValidFile(const std::string& filename);
};
