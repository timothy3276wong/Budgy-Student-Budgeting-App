#include "database/SqliteConnection.hpp"
#include "SqliteTestDatabase.hpp"
#include <iostream>
#include <utility>
using budgy::database::SqliteConnection;
int main() {
    try {
        for (const auto& path : {std::string{}, std::string("a\0b", 3)}) {
            bool rejected = false;
            try { SqliteConnection connection(path); }
            catch (const std::invalid_argument&) { rejected = true; }
            if (!rejected) throw std::runtime_error("Invalid path accepted");
        }
        SqliteTestDatabase fixture;
        bool rejected = false;
        try { SqliteConnection connection(fixture.path() + "/missing/budgy.db"); }
        catch (const std::runtime_error&) { rejected = true; }
        if (!rejected) throw std::runtime_error("Invalid directory accepted");
        SqliteConnection original(fixture.path());
        original.verify();
        SqliteConnection moved(std::move(original));
        if (original.isOpen() || !moved.isOpen()) throw std::runtime_error("Move failed");
        rejected = false;
        try { original.verify(); } catch (const std::logic_error&) { rejected = true; }
        if (!rejected) throw std::runtime_error("Moved connection usable");
        SqliteConnection assigned(":memory:");
        assigned = std::move(moved);
        assigned.verify();
        if (moved.isOpen()) throw std::runtime_error("Move assignment failed");
        std::cout << "Connection lifecycle and invalid paths passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
