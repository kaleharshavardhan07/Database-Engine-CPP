#include "Parser.h"
#include <algorithm>
#include <cctype>

using namespace std;

Parser::ParsedQuery Parser::parse(const string& sql) {
    ParsedQuery query;
    query.type = identify_command(sql);

    switch (query.type) {
        case CommandType::CREATE:
            query.table = extract_table_name(sql, CommandType::CREATE);
            query.columns = extract_columns(sql);
            query.primary_key = extract_primary_key(sql);
            break;
            
        case CommandType::INSERT:
            query.table = extract_table_name(sql, CommandType::INSERT);
            query.values = extract_values(sql);
            break;
            
        case CommandType::SELECT:
            query.table = extract_table_name(sql, CommandType::SELECT);
            query.columns = extract_columns(sql);
            query.where_clause = extract_where_clause(sql);
            break;
            
        case CommandType::UPDATE:
            query.table = extract_table_name(sql, CommandType::UPDATE);
            query.set_clause = extract_set_clause(sql);
            query.where_clause = extract_where_clause(sql);
            break;
            
        case CommandType::DELETE:
            query.table = extract_table_name(sql, CommandType::DELETE);
            query.where_clause = extract_where_clause(sql);
            break;
            
        default:
            throw runtime_error("Unsupported SQL command");
    }
    
    return query;
}

Parser::CommandType Parser::identify_command(const string& sql) {
    string lower_sql = sql;
    transform(lower_sql.begin(), lower_sql.end(), lower_sql.begin(), ::tolower);
    lower_sql = trim(lower_sql);

    if (lower_sql.rfind("create", 0) == 0) return CommandType::CREATE;
    if (lower_sql.rfind("insert", 0) == 0) return CommandType::INSERT;
    if (lower_sql.rfind("select", 0) == 0) return CommandType::SELECT;
    if (lower_sql.rfind("update", 0) == 0) return CommandType::UPDATE;
    if (lower_sql.rfind("delete", 0) == 0) return CommandType::DELETE;
    
    return CommandType::UNKNOWN;
}

string Parser::extract_table_name(const string& sql, CommandType type) {
    smatch matches;
    string pattern;
    
    switch (type) {
        case CommandType::CREATE:
            pattern = R"(create\s+table\s+(\w+))";
            break;
        case CommandType::INSERT:
            pattern = R"(insert\s+into\s+(\w+))";
            break;
        case CommandType::SELECT:
            pattern = R"(select\s+.+?\s+from\s+(\w+))";
            break;
        case CommandType::UPDATE:
            pattern = R"(update\s+(\w+)\s+set\s+)";
            break;
        case CommandType::DELETE:
            pattern = R"(delete\s+from\s+(\w+))";
            break;
        default:
            pattern = R"((\w+))";
    }
    
    regex re(pattern, regex_constants::icase);
    if (!regex_search(sql, matches, re)) {
        throw runtime_error("Failed to parse table name");
    }
    
    return matches[1].str();
}

vector<string> Parser::extract_columns(const string& sql) {
    vector<string> columns;
    
    string upper = sql; 
    transform(upper.begin(), upper.end(), upper.begin(), ::toupper);
    if (upper.find("CREATE") != string::npos) {
        size_t start = sql.find("(");
        size_t end = sql.rfind(")");
        if (start == string::npos || end == string::npos) {
            throw runtime_error("Invalid CREATE TABLE syntax");
        }
        
        string columns_str = sql.substr(start + 1, end - start - 1);
        columns = split_tokens(columns_str, ',');
        
        for (auto& col : columns) {
            size_t space_pos = col.find(" ");
            if (space_pos != string::npos) {
                col = trim(col.substr(0, space_pos));
            }
        }
    } 
    else if (upper.find("SELECT") != string::npos) {
        size_t select_pos = upper.find("SELECT");
        size_t select_end = select_pos + 6;
        size_t from_pos = upper.find("FROM", select_end);
        if (from_pos == string::npos) {
            throw runtime_error("Missing FROM clause");
        }
        
        string columns_str = sql.substr(select_end, from_pos - select_end);
        if (trim(columns_str) == "*") {
            return {};
        }
        columns = split_tokens(columns_str, ',');
    }
    
    for (auto& col : columns) {
        col = trim(col);
    }
    
    return columns;
}

vector<string> Parser::extract_values(const string& sql) {
    smatch matches;
    regex re(R"(values\s*\((.+)\))", regex_constants::icase);
    
    if (!regex_search(sql, matches, re)) {
        throw runtime_error("Invalid INSERT syntax");
    }
    
    string values_str = matches[1].str();
    vector<string> values = split_tokens(values_str, ',');
    
    for (auto& val : values) {
        val = trim(val);
        if (val.front() == '\'' && val.back() == '\'') {
            val = val.substr(1, val.length() - 2);
        }
    }
    
    return values;
}

string Parser::extract_where_clause(const string& sql) {
    string upper = sql; 
    transform(upper.begin(), upper.end(), upper.begin(), ::toupper);
    size_t where_pos = upper.find("WHERE");
    if (where_pos == string::npos) return "";
    return trim(sql.substr(where_pos + 5));
}

string Parser::trim(const string& str) {
    if (str.empty()) return str;
    size_t start = 0;
    while (start < str.size() && isspace(static_cast<unsigned char>(str[start]))) start++;
    if (start == str.size()) return "";
    size_t end = str.size();
    do { end--; } while (end > start && isspace(static_cast<unsigned char>(str[end])));
    return str.substr(start, end - start + 1);
}

vector<string> Parser::split_tokens(const string& str, char delimiter) {
    vector<string> tokens;
    string token;
    istringstream stream(str);
    
    while (getline(stream, token, delimiter)) {
        token = trim(token);
        if (!token.empty()) tokens.push_back(token);
    }
    
    return tokens;
}

string Parser::extract_primary_key(const string& sql) {
    // Simple support for either column-level or table-level PRIMARY KEY
    // Examples:
    //   CREATE TABLE t (id INT PRIMARY KEY, name TEXT)
    //   CREATE TABLE t (id INT, name TEXT, PRIMARY KEY (id))
    smatch m;
    regex col_level(R"((\w+)\s+\w+\s+primary\s+key)", regex_constants::icase);
    if (regex_search(sql, m, col_level)) {
        return m[1].str();
    }
    regex table_level(R"(primary\s+key\s*\((\w+)\))", regex_constants::icase);
    if (regex_search(sql, m, table_level)) {
        return m[1].str();
    }
    return "";
}

string Parser::extract_set_clause(const string& sql) {
    // Extract text between SET and WHERE (or end of string)
    string upper = sql;
    transform(upper.begin(), upper.end(), upper.begin(), ::toupper);
    size_t set_pos = upper.find(" SET ");
    if (set_pos == string::npos) return "";
    size_t where_pos = upper.find(" WHERE ", set_pos + 5);
    if (where_pos == string::npos) {
        return trim(sql.substr(set_pos + 5));
    }
    return trim(sql.substr(set_pos + 5, where_pos - (set_pos + 5)));
}