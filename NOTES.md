# Project Notes: C++ Database Engine with REST API

## Overview

This project implements a simple SQL-like database engine in C++ with a REST API using Crow. It supports basic SQL commands (CREATE, INSERT, SELECT, UPDATE, DELETE), persistent storage, write-ahead logging, and B-tree indexing.

---

## Main Components

### 1. `Database`

- **Purpose:** Central class managing tables, rows, SQL execution, and persistence.
- **Key Members:**
  - `std::unordered_map<std::string, Table> tables;` — All tables in the database.
  - `WAL wal;` — Write-ahead log for durability.
  - `std::mutex db_mutex;` — Thread safety.
- **Key Methods:**
  - `std::string execute(const std::string& sql);` — Parses and executes SQL commands.
  - `void createTable(...)` — Adds a new table.
  - `void insert(...)` — Inserts a row.
  - `std::vector<std::vector<std::string>> select(...)` — Runs SELECT queries.
  - `void update(...)` — Updates rows matching a condition.
  - `void remove(...)` — Deletes rows matching a condition.
  - `void save(const std::string& filename);` — Serializes DB to disk.
  - `void load(const std::string& filename);` — Loads DB from disk.

#### `Table` struct

- **Purpose:** Represents a single table.
- **Members:**
  - `std::vector<std::string> columns;` — Column names.
  - `std::vector<std::vector<std::string>> rows;` — All rows.
  - `std::unique_ptr<BTree> index;` — B-tree index for primary key.
  - `int primary_key_col;` — Index of primary key column.
  - `int get_col_index(const std::string& col_name) const;` — Helper to find column index.

---

### 2. `BTree`

- **Purpose:** Provides efficient O(log n) indexing for primary key lookups.
- **Key Members:**
  - `struct Node` — B-tree node, with keys, children, and records.
  - `std::unique_ptr<Node> root;` — Root node.
  - `int degree;` — B-tree degree (branching factor).
- **Key Methods:**
  - `void insert(int key, void* data);` — Insert a key and associated data.
  - `Record* search(int key);` — Find a record by key.
  - `void remove(int key);` — Remove a key.
  - Internal helpers: `split_child`, `insert_nonfull`, `remove_from_leaf`, etc.
- **Record struct:**
  - Holds a key and a pointer to the row data.

---

### 3. `WAL` (Write-Ahead Log)

- **Purpose:** Ensures durability and crash recovery by logging all changes before applying them.
- **Key Members:**
  - `std::ofstream log_file;` — Log file stream.
- **Key Methods:**
  - `void log(const std::string& entry);` — Write an operation to the log.
  - `void replay(Database& db);` — Replay log to restore state after crash.

---

### 4. `Parser`

- **Purpose:** Parses SQL strings into structured commands for the database engine.
- **Key Members:**
  - `enum CommandType { CREATE, INSERT, SELECT, UPDATE, DELETE, UNKNOWN };`
  - `struct ParsedQuery` — Holds parsed command info.
- **Key Methods:**
  - `ParsedQuery parse(const std::string& sql);` — Main entry point.
  - `CommandType identify_command(const std::string& sql);`
  - `std::string extract_table_name(const std::string& sql, CommandType type);`
  - `std::vector<std::string> extract_columns(const std::string& sql);`
  - `std::vector<std::string> extract_values(const std::string& sql);`
  - `std::string extract_where_clause(const std::string& sql);`
  - `static std::string trim(const std::string& str);` — Utility to trim whitespace.

---

### 5. `Server.cpp` (Crow REST API)

- **Purpose:** Exposes the database engine over HTTP using Crow.
- **Key Endpoints:**
  - `POST /query` — Accepts `{ "sql": "..." }` and returns results or errors.
  - `POST /backup` — Accepts `{ "path": "..." }` to save a backup.
  - `GET /health` — Returns server status.
  - `GET /stats` — (Stub) Returns DB stats.
- **LoggerMiddleware:** Logs all HTTP requests and responses.
- **Startup:** Loads `database.bin` and `wal.log` if present, recovers state, then starts the server.

---

## File Interactions

- `dbserver` (main server) and `test_db` (test runner) are built in `build/`.
- `database.bin` stores persistent data; `wal.log` stores the write-ahead log.
- All SQL parsing, execution, and persistence are handled in C++ (no external DB).

---

## How Functions Interact

- **Client** sends SQL via HTTP (`/query`) or direct C++ call (`Database::execute`).
- **Server** parses SQL with `Parser`, dispatches to `Database`.
- **Database** updates tables, uses `BTree` for fast lookups, logs changes with `WAL`.
- **Persistence**: On shutdown or backup, `Database::save` writes all data to `database.bin`.
- **Recovery**: On startup, `Database::load` and `WAL::replay` restore state.

---

## Extending the Project

- Add new SQL commands by extending `Parser` and `Database`.
- Add new endpoints in `Server.cpp` for more API features.
- Improve concurrency with more fine-grained locking.
- Add more tests in `tests/` for new features.

---

For further details, see code comments in each header and source file.

---

# Detailed Function Reference

---

## Database Class

### Public Methods

- **std::string execute(const std::string& sql)**

  - Main entry point for executing SQL commands.
  - Parses the SQL using `Parser`, dispatches to the appropriate method (`createTable`, `insert`, `select`, `update`, `remove`).
  - Returns a result string or throws on error.
- **void createTable(const std::string& name, const std::vector[std::string](std::string)& columns, const std::string& primary_key = "")**

  - Adds a new table to the database.
  - Initializes columns, sets the primary key, and creates a BTree index.
  - Logs the operation to the WAL.
- **void insert(const std::string& table, const std::vector[std::string](std::string)& values)**

  - Inserts a new row into the specified table.
  - Checks for duplicate primary key using the BTree index.
  - Adds the row and updates the index.
  - Logs the operation to the WAL.
- **std::vector[std::vectorstd::string<> select(const std::string& table, const std::vector](std::vector%3Cstd::string)[std::string](std::string)& columns, const std::string& where = "")**

  - Retrieves rows from a table, optionally filtered by a WHERE clause.
  - Uses the BTree index for fast lookup if possible, otherwise scans all rows.
  - Returns the selected rows as a vector of vectors.
- **void update(const std::string& table, const std::string& set, const std::string& where)**

  - Updates rows in a table matching the WHERE clause.
  - If the primary key is updated, updates the BTree index accordingly.
  - Logs the operation to the WAL.
- **void remove(const std::string& table, const std::string& where)**

  - Deletes rows from a table matching the WHERE clause.
  - Uses the BTree index for fast deletion if possible.
  - Logs the operation to the WAL.
- **void save(const std::string& filename)**

  - Serializes all tables, columns, rows, and indexes to a binary file.
- **void load(const std::string& filename)**

  - Loads the database state from a binary file.

### Private Methods

- **std::vector[std::string](std::string) tokenize(const std::string& str, char delim)**

  - Splits a string by a delimiter.
- **bool evaluate_condition(const std::vector[std::string](std::string)& row, const std::string& condition)**

  - Evaluates a simple condition (e.g., `col = val`) on a row.
- **std::string serialize_row(const std::vector[std::string](std::string)& row)**

  - Converts a row to a string for storage/logging.
- **std::vector[std::string](std::string) deserialize_row(const std::string& data)**

  - Parses a serialized row string back into a vector.
- **std::vector[std::string](std::string) parse_set_clause(const std::string& set)**

  - Parses the SET clause of an UPDATE statement into column and value.

---

## Table Struct

- **int get_col_index(const std::string& col_name) const**
  - Returns the index of a column by name, throws if not found.

---

## BTree Class

### Public Methods

- **void insert(int key, void* data)**

  - Inserts a key and associated data into the B-tree.
  - Handles root splitting if necessary.
- **Record* search(int key)**

  - Finds and returns a pointer to the record with the given key, or nullptr if not found.
- **void remove(int key)**

  - Removes a key and its associated data from the B-tree.
  - Handles node merging and rebalancing as needed.

### Private Methods

- **void split_child(Node* parent, int index)**

  - Splits a full child node during insertion.
- **void insert_nonfull(Node* node, int key, void* data)**

  - Inserts a key into a node that is not full.
- **Record* search(Node* node, int key)**

  - Recursive helper for search.
- **void remove(Node* node, int key)**

  - Recursive helper for remove.
- **void remove_from_leaf(Node* node, int idx)**

  - Removes a key from a leaf node.
- **void remove_from_nonleaf(Node* node, int idx)**

  - Removes a key from a non-leaf node, handling predecessor/successor.
- **void borrow_from_prev(Node* node, int idx)**

  - Borrows a key from the previous sibling.
- **void borrow_from_next(Node* node, int idx)**

  - Borrows a key from the next sibling.
- **void merge(Node* node, int idx)**

  - Merges a node with its sibling.
- **void fill(Node* node, int idx)**

  - Ensures a child node has enough keys before deletion.
- **int find_key(Node* node, int key)**

  - Finds the index of a key in a node.

### Record Struct

- **Record(int k, void* d)**

  - Constructor for a record (key, data pointer).
- **~Record()**

  - Destructor, deletes the associated row data.

---

## WAL Class

- **WAL(const std::string& filename = "wal.log")**

  - Constructor, opens the log file for appending.
- **void log(const std::string& operation)**

  - Appends an operation to the log file.
- **void replay(Database& db)**

  - Reads the log file and replays each operation on the database.
- **void clear()**

  - Truncates the log file.

---

## Parser Class

### Public Methods

- **ParsedQuery parse(const std::string& sql)**

  - Parses an SQL string and returns a structured query.
- **static std::string trim(const std::string& str)**

  - Removes leading and trailing whitespace.

### Private Methods

- **CommandType identify_command(const std::string& sql)**

  - Determines the type of SQL command.
- **std::string extract_table_name(const std::string& sql, CommandType type)**

  - Extracts the table name from an SQL statement.
- **std::vector[std::string](std::string) extract_columns(const std::string& sql)**

  - Extracts column names from CREATE or SELECT statements.
- **std::vector[std::string](std::string) extract_values(const std::string& sql)**

  - Extracts values from an INSERT statement.
- **std::string extract_where_clause(const std::string& sql)**

  - Extracts the WHERE clause from a statement.
- **std::vector[std::string](std::string) split_tokens(const std::string& str, char delimiter)**

  - Splits a string into tokens, trimming whitespace.

---

## Server (Crow REST API)

- **LoggerMiddleware**

  - Logs each HTTP request and response.
- **Endpoints:**

  - **POST /query**: Accepts JSON with `"sql"` field, executes the SQL, returns result or error.
  - **POST /backup**: Accepts JSON with `"path"` field, saves a backup of the database.
  - **GET /health**: Returns a simple status message.
  - **GET /stats**: (Stub) Returns database stats.
