#include "Database.h"
#include <sstream>
#include <algorithm>
#include <stdexcept>
#include <utility>
#include <cstring>
#include "Parser.h"

using namespace std;

string Database::execute(const string& sql) {
    lock_guard<mutex> lock(db_mutex);
    Parser parser;
    auto query = parser.parse(sql);

    switch (query.type) {
        case Parser::CommandType::CREATE:
            createTable(query.table, query.columns, query.primary_key);
            return "Table created";
            
        case Parser::CommandType::INSERT:
            insert(query.table, query.values);
            return to_string(query.values.size()) + " row(s) inserted";
            
        case Parser::CommandType::SELECT: {
            auto results = select(query.table, query.columns, query.where_clause);
            if (results.empty()) return "No results";
            
            ostringstream oss;
            // Print header
            const auto& cols = tables[query.table].columns;
            for (const auto& col : query.columns.empty() ? cols : query.columns) 
                oss << col << "\t";
            oss << "\n";
            
            // Print rows
            for (const auto& row : results) {
                for (const auto& col : row) oss << col << "\t";
                oss << "\n";
            }
            return oss.str();
        }
        
        case Parser::CommandType::UPDATE:
            update(query.table, query.set_clause, query.where_clause);
            return "Rows updated";
        
        case Parser::CommandType::DELETE:
            remove(query.table, query.where_clause);
            return "Rows deleted";
            
        default:
            throw runtime_error("Unsupported command");
    }
}

void Database::createTable(const string& name, 
                         const vector<string>& columns,
                         const string& primary_key) {
    if (tables.count(name)) {
        throw runtime_error("Table already exists");
    }

    Table table;
    table.columns = columns;
    
    if (!primary_key.empty()) {
        table.primary_key_col = table.get_col_index(primary_key);
    } else {
        table.primary_key_col = 0;
    }
    
    table.index = make_unique<BTree>();
    tables[name] = move(table);
    wal.log("CREATE TABLE " + name + " (" + primary_key + ")");
}

void Database::insert(const string& table, const vector<string>& values) {
    auto& t = tables.at(table);
    if (values.size() != t.columns.size()) {
        throw runtime_error("Column count doesn't match value count");
    }

    // Check for duplicate primary key
    int key = stoi(values[t.primary_key_col]);
    if (t.index->search(key)) {
        throw runtime_error("Duplicate primary key");
    }

    t.rows.push_back(values);
    // Point index to the row stored inside Table::rows to avoid duplicate allocation
    t.index->insert(key, &t.rows.back());
    
    wal.log("INSERT INTO " + table + " VALUES (" + serialize_row(values) + ")");
}

vector<vector<string>> Database::select(const string& table, 
                                     const vector<string>& columns,
                                     const string& where) {
    const auto& t = tables.at(table);
    vector<vector<string>> results;
    
    // Determine which columns to select
    vector<int> col_indices;
    if (columns.empty()) {
        // Select all columns
        for (int i = 0; i < t.columns.size(); i++) 
            col_indices.push_back(i);
    } else {
        for (const auto& col : columns) {
            col_indices.push_back(t.get_col_index(col));
        }
    }

    if (where.empty()) {
        // Return all rows
        for (const auto& row : t.rows) {
            vector<string> result_row;
            for (int idx : col_indices) {
                result_row.push_back(row[idx]);
            }
            results.push_back(result_row);
        }
        return results;
    }
    
    // Use index if possible
    auto eq_pos = where.find('=');
    if (eq_pos != string::npos) {
        string col = Parser::trim(where.substr(0, eq_pos));
        string val = Parser::trim(where.substr(eq_pos + 1));
        
        if (col == t.columns[t.primary_key_col]) {
            int key = stoi(val);
            auto record = t.index->search(key);
            if (record) {
                const auto& row = *static_cast<vector<string>*>(record->data);
                vector<string> result_row;
                for (int idx : col_indices) {
                    result_row.push_back(row[idx]);
                }
                results.push_back(result_row);
            }
            return results;
        }
    }
    
    // Full scan for complex conditions
    for (const auto& row : t.rows) {
        if (evaluate_condition(row, where)) {
            vector<string> result_row;
            for (int idx : col_indices) {
                result_row.push_back(row[idx]);
            }
            results.push_back(result_row);
        }
    }
    
    return results;
}

void Database::update(const string& table, const string& set, const string& where) {
    auto& t = tables.at(table);
    auto set_parts = parse_set_clause(set);
    int col_idx = t.get_col_index(set_parts[0]);
    string new_value = set_parts[1];

    int updated_count = 0;
    for (auto& row : t.rows) {
        if (evaluate_condition(row, where)) {
            // Update primary key requires index update
            if (col_idx == t.primary_key_col) {
                int old_key = stoi(row[col_idx]);
                int new_key = stoi(new_value);
                t.index->remove(old_key);
                row[col_idx] = new_value;
                t.index->insert(new_key, &row);
            } else {
                row[col_idx] = new_value;
            }
            updated_count++;
        }
    }

    wal.log("UPDATE " + table + " SET " + set + " WHERE " + where);
}

void Database::remove(const string& table, const string& where) {
    auto& t = tables.at(table);
    
    // Use index if possible
    auto eq_pos = where.find('=');
    if (eq_pos != string::npos) {
        string col = Parser::trim(where.substr(0, eq_pos));
        string val = Parser::trim(where.substr(eq_pos + 1));
        
        if (col == t.columns[t.primary_key_col]) {
            int key = stoi(val);
            t.index->remove(key);
            t.rows.erase(
                remove_if(t.rows.begin(), t.rows.end(),
                    [key, &t](const vector<string>& row) {
                        return stoi(row[t.primary_key_col]) == key;
                    }),
                t.rows.end());
            wal.log("DELETE FROM " + table + " WHERE " + where);
            return;
        }
    }
    
    // Full scan for complex conditions
    t.rows.erase(
        remove_if(t.rows.begin(), t.rows.end(),
            [this, &where](const vector<string>& row) {
                return evaluate_condition(row, where);
            }),
        t.rows.end());
    
    // Rebuild index
    t.index = make_unique<BTree>();
    for (auto& row : t.rows) {
        int key = stoi(row[t.primary_key_col]);
        t.index->insert(key, &row);
    }
    
    wal.log("DELETE FROM " + table + " WHERE " + where);
}

void Database::save(const string& filename) {
    ofstream file(filename, ios::binary);
    if (!file) throw runtime_error("Failed to open file for writing");

    // Write table count
    size_t table_count = tables.size();
    file.write(reinterpret_cast<char*>(&table_count), sizeof(table_count));

    for (const auto& [name, table] : tables) {
        // Write table name
        size_t name_len = name.size();
        file.write(reinterpret_cast<char*>(&name_len), sizeof(name_len));
        file.write(name.c_str(), name_len);

        // Write columns
        size_t col_count = table.columns.size();
        file.write(reinterpret_cast<char*>(&col_count), sizeof(col_count));
        for (const auto& col : table.columns) {
            size_t col_len = col.size();
            file.write(reinterpret_cast<char*>(&col_len), sizeof(col_len));
            file.write(col.c_str(), col_len);
        }

        // Write primary key index
        file.write(reinterpret_cast<const char*>(&table.primary_key_col), 
                 sizeof(table.primary_key_col));

        // Write rows
        size_t row_count = table.rows.size();
        file.write(reinterpret_cast<char*>(&row_count), sizeof(row_count));
        for (const auto& row : table.rows) {
            string row_data = serialize_row(row);
            size_t row_len = row_data.size();
            file.write(reinterpret_cast<char*>(&row_len), sizeof(row_len));
            file.write(row_data.c_str(), row_len);
        }
    }
}

void Database::load(const string& filename) {
    ifstream file(filename, ios::binary);
    if (!file) throw runtime_error("Failed to open file for reading");

    tables.clear();

    // Read table count
    size_t table_count;
    file.read(reinterpret_cast<char*>(&table_count), sizeof(table_count));

    for (size_t i = 0; i < table_count; i++) {
        // Read table name
        size_t name_len;
        file.read(reinterpret_cast<char*>(&name_len), sizeof(name_len));
        string name(name_len, '\0');
        file.read(&name[0], name_len);

        // Read columns
        size_t col_count;
        file.read(reinterpret_cast<char*>(&col_count), sizeof(col_count));
        vector<string> columns(col_count);
        for (size_t j = 0; j < col_count; j++) {
            size_t col_len;
            file.read(reinterpret_cast<char*>(&col_len), sizeof(col_len));
            string col(col_len, '\0');
            file.read(&col[0], col_len);
            columns[j] = col;
        }

        // Read primary key index
        int primary_key_col;
        file.read(reinterpret_cast<char*>(&primary_key_col), sizeof(primary_key_col));

        // Create table
        Table table;
        table.columns = columns;
        table.primary_key_col = primary_key_col;
        table.index = make_unique<BTree>();

        // Read rows
        size_t row_count;
        file.read(reinterpret_cast<char*>(&row_count), sizeof(row_count));
        for (size_t j = 0; j < row_count; j++) {
            size_t row_len;
            file.read(reinterpret_cast<char*>(&row_len), sizeof(row_len));
            string row_data(row_len, '\0');
            file.read(&row_data[0], row_len);
            vector<string> row = deserialize_row(row_data);
            table.rows.push_back(row);

            // Update index
            int key = stoi(row[primary_key_col]);
            table.index->insert(key, &table.rows.back());
        }

        tables[name] = move(table);
    }
}

bool Database::evaluate_condition(const vector<string>& row, const string& condition) {
    if (condition.empty()) return true;

    // Simple equality check for now
    size_t op_pos = condition.find_first_of("=<>");
    if (op_pos == string::npos) return false;

    string col = Parser::trim(condition.substr(0, op_pos));
    string op = Parser::trim(condition.substr(op_pos, 1));
    string val = Parser::trim(condition.substr(op_pos + 1));

    // Find column index by name against the first table with matching row schema
    int col_idx = -1;
    for (const auto& kv : tables) {
        const auto& cols = kv.second.columns;
        if (cols.size() != row.size()) continue;
        for (size_t i = 0; i < cols.size(); i++) {
            if (cols[i] == col) { col_idx = static_cast<int>(i); break; }
        }
        if (col_idx != -1) break;
    }
    if (col_idx == -1) return false;

    string row_val = row[col_idx];

    if (op == "=") {
        return row_val == val;
    } else if (op == "<") {
        return row_val < val;
    } else if (op == ">") {
        return row_val > val;
    }

    return false;
}

string Database::serialize_row(const vector<string>& row) {
    stringstream ss;
    for (size_t i = 0; i < row.size(); i++) {
        if (i != 0) ss << "|";
        ss << row[i];
    }
    return ss.str();
}

vector<string> Database::deserialize_row(const string& data) {
    vector<string> row;
    stringstream ss(data);
    string item;
    while (getline(ss, item, '|')) {
        row.push_back(item);
    }
    return row;
}

vector<string> Database::parse_set_clause(const string& set) {
    size_t eq_pos = set.find('=');
    if (eq_pos == string::npos) {
        throw runtime_error("Invalid SET clause");
    }
    return {Parser::trim(set.substr(0, eq_pos)), Parser::trim(set.substr(eq_pos + 1))};
}

vector<string> Database::tokenize(const string& str, char delim) {
    vector<string> tokens;
    string token;
    istringstream stream(str);
    while (getline(stream, token, delim)) {
        tokens.push_back(token);
    }
    return tokens;
}