#include <crow.h>
#include "Database.h"
#include <iostream>
#include <fstream>
#include <chrono>
#include <iomanip>

using namespace std;

// Logger middleware to log requests
struct LoggerMiddleware {
    struct context {};
    
    void before_handle(crow::request& req, crow::response& res, context& ctx) {
        auto now = chrono::system_clock::now();
        auto now_time = chrono::system_clock::to_time_t(now);
        cout << "[" << put_time(localtime(&now_time), "%Y-%m-%d %H:%M:%S") << "] "
             << crow::method_name(req.method) << " " << req.url << endl;
    }
    
    void after_handle(crow::request& req, crow::response& res, context& ctx) {
        // Log response status
        cout << "  -> " << res.code << endl; // Removed crow::status_string
    }
};

int main() {
    // Initialize database
    Database db;
    const string db_file = "database.bin";
    const string wal_file = "wal.log";
    
    // Attempt to load existing database
    try {
        cout << "Loading database from " << db_file << "..." << endl;
        db.load(db_file);
        cout << "Database loaded successfully" << endl;
        
        // Replay WAL if exists
        ifstream wal_check(wal_file);
        if (wal_check.good()) {
            wal_check.close();
            cout << "Recovering from WAL..." << endl;
            WAL wal(wal_file);
            wal.replay(db);
            db.save(db_file); // Save recovered state
            cout << "WAL recovery complete" << endl;
        }
    } catch (const exception& e) {
        cerr << "Database initialization error: " << e.what() << endl;
        cerr << "Starting with fresh database" << endl;
    }

    // Create Crow app with logger middleware
    crow::App<LoggerMiddleware> app;
    
    // Database backup endpoint
    CROW_ROUTE(app, "/backup")
    .methods("POST"_method)([&db, &db_file](const crow::request& req) {
        try {
            auto body = crow::json::load(req.body);
            string backup_file = db_file;
            
            if (body && body.has("path")) {
                backup_file = body["path"].s();
            }
            
            db.save(backup_file);
            return crow::response(200, "Database backed up to " + backup_file);
        } catch (const exception& e) {
            return crow::response(500, string("Backup failed: ") + e.what());
        }
    });
    
    // Main query endpoint
    CROW_ROUTE(app, "/query")
    .methods("POST"_method)([&db, &db_file](const crow::request& req) {
        try {
            auto body = crow::json::load(req.body);
            if (!body || !body.has("sql")) {
                return crow::response(400, "Invalid request - expected JSON with 'sql' field");
            }
            
            string sql = body["sql"].s();
            string result = db.execute(sql);
            
            // Auto-save after successful query that modifies data
            if (sql.find("INSERT") == 0 || sql.find("UPDATE") == 0 || 
                sql.find("DELETE") == 0 || sql.find("CREATE") == 0) {
                db.save(db_file);
            }
            
            return crow::response{result};
        } catch (const exception& e) {
            return crow::response(500, string("Query execution error: ") + e.what());
        }
    });
    
    // Health check endpoint
    CROW_ROUTE(app, "/health")([]() {
        return crow::response(200, "Database server is running");
    });
    
    // Database statistics endpoint
    CROW_ROUTE(app, "/stats")([&db]() {
        crow::json::wvalue stats;
        // stats["tables"] = db.get_table_count(); // Commented out, not implemented
        return crow::response(stats);
    });
    
    // Configuration
    const int PORT = 8080;
    const int THREADS = 4;
    
    cout << "Starting database server on port " << PORT << " with " << THREADS << " threads" << endl;
    
    // Set up signal handling for graceful shutdown
    // app.signal_clear(); // Not supported in this Crow version
    // app.signal(SIGINT, [](int) {
    //     cout << "\nShutting down server..." << endl;
    //     crow::logger::shutdown();
    // });
    
    // Start server
    app.port(PORT)
       .multithreaded()
       .concurrency(THREADS)
       .run();
       
    // Final save on shutdown
    cout << "Saving database before shutdown..." << endl;
    db.save(db_file);
    cout << "Database server stopped" << endl;
    
    return 0;
}