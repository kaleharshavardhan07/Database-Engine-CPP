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
