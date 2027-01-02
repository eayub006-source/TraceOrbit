// TraceOrbit entry point. Initializes the application controller, runs it, and
// shuts it down. All logic lives in Application and the modules it coordinates.

#include <iostream>
#include <string>

#include "Application.h"

int main(int argc, char** argv) {
    const std::string dataDirectory = argc > 1 ? argv[1] : "data";

    Application application(dataDirectory);
    ValidationResult initialized = application.initialize();
    if (!initialized.valid) {
        std::cerr << "TraceOrbit: initialization failed [" << initialized.field << "]: "
                  << initialized.reason << "\n";
        return 1;
    }

    int exitCode = application.run(std::cin, std::cout);
    application.shutdown();
    return exitCode;
}
