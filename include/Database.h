#pragma once
#include <vector>
#include <unordered_map>
#include <string>
#include <memory>
#include <fstream>
#include <mutex>
#include "BTree.h"
#include "WAL.h"
#include "Parser.h"

class Database {
public:
    struct Table {
        std::vector<std::string> columns;
        std::vector<std::vector<std::string>> rows;
        std::unique_ptr<BTree> index;
        int primary_key_col = 0;
        
        int get_col_index(const std::string& col_name) const {
            auto it = std::find(columns.begin(), columns.end(), col_name);
            if (it == columns.end()) throw std::runtime_error("Column not found");
            return std::distance(columns.begin(), it);
        }
    };

    std::string execute(const std::string& sql);
    
    void createTable(const std::string& name, 
                   const std::vector<std::string>& columns,
                   const std::string& primary_key = "");
    
    void insert(const std::string& table, 
              const std::vector<std::string>& values);
    
    std::vector<std::vector<std::string>> 
    select(const std::string& table, 
         const std::vector<std::string>& columns,
         const std::string& where = "");
    
    void update(const std::string& table, 
              const std::string& set, 
              const std::string& where);
    
    void remove(const std::string& table, 
              const std::string& where);

    void save(const std::string& filename);
    void load(const std::string& filename);

private:
    std::unordered_map<std::string, Table> tables;
    WAL wal;
    std::mutex db_mutex;
    
    std::vector<std::string> tokenize(const std::string& str, char delim);
    bool evaluate_condition(const std::vector<std::string>& row, 
                          const std::string& condition);
    std::string serialize_row(const std::vector<std::string>& row);
    std::vector<std::string> deserialize_row(const std::string& data);
    std::vector<std::string> parse_set_clause(const std::string& set);
};