#include <fstream>
#include <iostream>
#include <sstream>
#include "lexer.h"

int main() {
    std::ifstream archivo("entrada.c");
    if (!archivo.is_open()) {
        std::cerr << "No se pudo abrir entrada.c\n";
        return 1;
    }

    std::ostringstream buffer;
    buffer << archivo.rdbuf();

    AnalizadorLexico lexer(buffer.str());
    lexer.analizar();
    lexer.guardarTokensArchivo("tokens.txt");

    std::cout << "Tokens generados: " << lexer.getTokens().size() << "\n";
    std::cout << "Errores lexicos: " << lexer.getErrores().size() << "\n";

    for (const auto& err : lexer.getErrores()) {
        std::cout << "[Error linea " << err.linea << ", col " << err.columna << "] "
                  << err.mensaje << "\n";
    }

    return 0;
}