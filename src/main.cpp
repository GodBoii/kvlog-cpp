#include "kvlog.hpp"

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage:\n"
                  << "  kvlog_cli <dbfile> put <key> <value>\n"
                  << "  kvlog_cli <dbfile> get <key>\n"
                  << "  kvlog_cli <dbfile> del <key>\n"
                  << "  kvlog_cli <dbfile> keys\n"
                  << "  kvlog_cli <dbfile> compact\n"
                  << "  kvlog_cli <dbfile> stats\n";
        return 1;
    }

    try {
        kvlog::Store store(argv[1]);
        const std::string cmd = argv[2];

        if (cmd == "put" && argc >= 5) {
            store.put(argv[3], argv[4]);
            std::cout << "OK\n";
            return 0;
        }
        if (cmd == "get" && argc >= 4) {
            const auto val = store.get(argv[3]);
            if (!val.has_value()) {
                std::cout << "(nil)\n";
                return 2;
            }
            std::cout << *val << "\n";
            return 0;
        }
        if (cmd == "del" && argc >= 4) {
            std::cout << (store.remove(argv[3]) ? "DELETED\n" : "NOT_FOUND\n");
            return 0;
        }
        if (cmd == "keys") {
            for (const auto& k : store.keys()) {
                std::cout << k << "\n";
            }
            return 0;
        }
        if (cmd == "compact") {
            store.compact();
            std::cout << "COMPACTED\n";
            return 0;
        }
        if (cmd == "stats") {
            const auto s = store.stats();
            std::cout << "live_keys=" << s.live_keys
                      << " total_records=" << s.total_records
                      << " stale_records=" << s.stale_records
                      << " file_bytes=" << s.file_bytes
                      << " corrupted_tail_bytes=" << s.corrupted_tail_bytes << "\n";
            return 0;
        }
        std::cerr << "Invalid command or missing arguments\n";
        return 1;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
