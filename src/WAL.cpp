#include "WAL.h"
#include "Database.h"
#include <iostream>

static thread_local bool wal_replaying = false;

void WAL::log(const std::string& operation) {
    if (wal_replaying) return; // suppress logging during replay
    if (!logfile.is_open()) {
        logfile.open("wal.log", std::ios::app);
    }
    logfile << operation << std::endl;
    logfile.flush();
}

void WAL::replay(Database& db) {
    logfile.close();
    std::ifstream file("wal.log");
    std::string line;
    
    wal_replaying = true;
    while (std::getline(file, line)) {
        try {
            db.execute(line);
        } catch (const std::exception& e) {
            std::cerr << "WAL replay error: " << e.what() << std::endl;
        }
    }
    wal_replaying = false;
    
    clear();
}

void WAL::clear() {
    logfile.open("wal.log", std::ios::trunc);
    logfile.close();
}