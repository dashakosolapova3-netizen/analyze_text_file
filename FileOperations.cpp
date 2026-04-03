#include "FileOperations.h" 
#include <filesystem>       

namespace fs = std::filesystem; 

// Проверка существования директории
bool FileOperations::directoryExists(const std::string& path) {
    try {
        // Проверяем, существует ли путь и является ли он директорией
        return fs::exists(path) && fs::is_directory(path);
    }
    catch (...) {
        // Обработка любых исключений
        return false;
    }
}

// Получение расширения файла
std::string FileOperations::getFileExtension(const std::string& filename) {
    fs::path p(filename);          // Создание объекта пути
    return p.extension().string(); // Возврат расширения 
}

// Получение имени файла без расширения
std::string FileOperations::getFileNameWithoutExtension(const std::string& filename) {
    fs::path p(filename);       // Создание объекта пути
    return p.stem().string();   // Возврат имени без расширения
}

// Получение списка файлов в директории
std::vector<std::string> FileOperations::getFilesInDirectory(
    const std::string& dirPath,
    const std::string& extension  // Фильтр по расширению 
) {
    std::vector<std::string> files;  // Результирующий список файлов

    try {
        // Итерация по всем элементам в директории
        for (const auto& entry : fs::directory_iterator(dirPath)) {
            // Проверяем, что это обычный файл
            if (entry.is_regular_file()) {
                std::string filepath = entry.path().string();

                // Если расширение не указано или совпадает с заданным
                if (extension.empty() || getFileExtension(filepath) == extension) {
                    files.push_back(filepath);  // Добавляем файл в список
                }
            }
        }
    }
    catch (...) {
        
    }

    return files;
}

// Получение размера файла в байтах
uintmax_t FileOperations::getFileSize(const std::string& filename) {
    try {
        return fs::file_size(filename);  // Получаем размер файла
    }
    catch (...) {
        return 0;  // Возвращаем 0 при ошибке
    }
}

// Проверка валидности файла
bool FileOperations::isValidFile(const std::string& filename) {
    try {
        // Проверяем, существует ли файл и является ли обычным файлом
        return fs::exists(filename) && fs::is_regular_file(filename);
    }
    catch (...) {
        return false;  // Возвращаем false при ошибке
    }
}