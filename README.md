# C++ Database Engine with REST API

## Project Structure

```
DATABASE_ENGINE_CPP/
├── include/         # Header files (Database.h, BTree.h, WAL.h, Parser.h)
├── src/             # Implementation (Database.cpp, BTree.cpp, WAL.cpp, Parser.cpp, Server.cpp)
├── tests/           # Test code (test_db.cpp)
├── build/           # Build output (dbserver, test_db, database.bin, wal.log)
├── CMakeLists.txt   # Build configuration
└── README.md        # This file
```

## Build Instructions

1. **Install dependencies:**

   - C++17 compiler (g++ 11+ recommended)
   - [Crow](https://github.com/CrowCpp/Crow) (header-only, set include path in CMakeLists.txt)
   - `libasio-dev` or `libboost-all-dev` (for Crow)
   - CMake 3.12+
2. **Build the project:**

   ```bash
   mkdir build
   cd build
   cmake ..
   make -j4 test_db
   ```

   This will produce:

   - `dbserver` (main server)
   - `test_db` (test runner)

## Running the Server

From the `build` directory:

```bash
./dbserver  or to test ./db_test
```

- The server listens on port **8080** by default.
- Database files (`database.bin`, `wal.log`) are created in the same directory.

## REST API Usage

### 1. Health Check

```bash
curl http://localhost:8080/health
```

### 2. Execute SQL Query

```bash
curl -X POST http://localhost:8080/query \
  -H "Content-Type: application/json" \
  -d '{"sql":"CREATE TABLE users (id INT, name TEXT)"}'

curl -X POST http://localhost:8080/query \
  -H "Content-Type: application/json" \
  -d '{"sql":"INSERT INTO users VALUES (1, 'harsh')"}'

curl -X POST http://localhost:8080/query \
  -H "Content-Type: application/json" \
  -d '{"sql":"SELECT * FROM users"}'
```

### 3. Backup Endpoint

```bash
curl -X POST http://localhost:8080/backup \
  -H "Content-Type: application/json" \
  -d '{"path":"backup.bin"}'
```

### 4. Stats Endpoint

```bash
curl http://localhost:8080/stats
```

## Running Tests

From the `build` directory:

```bash
./test_db
```

**Sample Output:**

```
Table created
2 row(s) inserted
2 row(s) inserted
id      name
1       Alice
2       Bob
Rows updated
id      name
1       Alice
2       Charlie
Rows deleted
id      name
2       Charlie
All tests passed.
```

**Sample test code (`tests/test_db.cpp`):**

```cpp
#include "Database.h"
#include <iostream>
#include <vector>
#include <string>

int main() {
    Database db;
    try {
        // Test CREATE TABLE
        std::cout << db.execute("CREATE TABLE users (id INT, name TEXT)") << std::endl;
        // Test INSERT
        std::cout << db.execute("INSERT INTO users VALUES (1, 'Alice')") << std::endl;
        std::cout << db.execute("INSERT INTO users VALUES (2, 'Bob')") << std::endl;
        // Test SELECT
        std::cout << db.execute("SELECT * FROM users") << std::endl;
        // Test UPDATE
        std::cout << db.execute("UPDATE users SET name = 'Charlie' WHERE id = 2") << std::endl;
        std::cout << db.execute("SELECT * FROM users") << std::endl;
        // Test DELETE
        std::cout << db.execute("DELETE FROM users WHERE id = 1") << std::endl;
        std::cout << db.execute("SELECT * FROM users") << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << std::endl;
        return 1;
    }
    std::cout << "All tests passed." << std::endl;
    return 0;
}
```

## File Locations

- **database.bin**: Main database file (created in `build/` or wherever you run the server)
- **wal.log**: Write-ahead log for crash recovery
- **backup.bin**: Created if you use the backup endpoint

## Troubleshooting

- If you get errors about missing `asio.hpp`, install `libasio-dev` or `libboost-all-dev`.
- If you change the schema or code, delete `database.bin` and `wal.log` to start fresh.
- For Crow API errors, ensure you are using a compatible Crow version and check the code for correct API usage.

---

For further development, see the code comments and each module's header for extension points and design details.

-- CREATE
CREATE TABLE users (id INT, name TEXT, age INT)

-- INSERT
INSERT INTO users VALUES (1, 'John', 25)

-- SELECT
SELECT name, age FROM users WHERE id = 1

-- UPDATE
UPDATE users SET name = 'Alice' WHERE age > 30

-- DELETE
DELETE FROM users WHERE id = 5

6. Error Handling
   The parser throws std::runtime_error for:

Unsupported commands

Malformed SQL syntax

Missing clauses (e.g., no VALUES in INSERT)
