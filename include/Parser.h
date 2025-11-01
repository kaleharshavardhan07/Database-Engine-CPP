#pragma once
#include <vector>
#include <string>
#include <regex>
#include <stdexcept>

class Parser {
public:
    enum class CommandType {
        CREATE, INSERT, SELECT, UPDATE, DELETE, UNKNOWN
    };

    struct ParsedQuery {
        CommandType type;
        std::string table;
        std::vector<std::string> columns;
        std::vector<std::string> values;
        std::string where_clause;
        std::string primary_key; // parsed from CREATE TABLE ... PRIMARY KEY (...)
        std::string set_clause;   // parsed from UPDATE ... SET ...
    };

    ParsedQuery parse(const std::string& sql);
    static std::string trim(const std::string& str);

private:
    CommandType identify_command(const std::string& sql);
    std::string extract_table_name(const std::string& sql, CommandType type);
    std::vector<std::string> extract_columns(const std::string& sql);
    std::vector<std::string> extract_values(const std::string& sql);
    std::string extract_where_clause(const std::string& sql);
    std::string extract_primary_key(const std::string& sql);
    std::string extract_set_clause(const std::string& sql);
    
    std::vector<std::string> split_tokens(const std::string& str, char delimiter);
};