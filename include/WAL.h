#pragma once
#include <fstream>
#include <string>

class Database; // Forward declaration

class WAL {
public:
    WAL(const std::string& filename = "wal.log") 
        : logfile(filename, std::ios::app) {}
    
    void log(const std::string& operation);
    void replay(Database& db);
    void clear();

private:
    std::ofstream logfile;
};