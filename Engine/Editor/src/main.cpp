#include "application.h"
#include <iostream>

int main(int argc, char** argv) {

    try {
        Application app;
        app.run(argc > 1 ? argv[1] : ".");
    } catch (const std::exception& error) {
        std::cerr << error.what() << "\nUsage: Engine.exe <project directory containing assets and maps>\n";
        return 1;
    }
    return 0;
}
