#include <fstream>
#include <iostream>
#include <sstream>
#include "../AnalizadorLexico/lexer.h"
#include "parser.h"

int main() {
    // 1. Abrir el archivo de prueba entrada.c ubicado en la carpeta AnalizadorLexico
    std::ifstream archivo("../AnalizadorLexico/entradaErronea.c");
    if (!archivo.is_open()) {
        std::cerr << "Error: No se pudo abrir ../AnalizadorLexico/entrada.c\n";
        return 1;
    }

    std::ostringstream buffer;
    buffer << archivo.rdbuf();

    // 2. Fase 1: Análisis Léxico
    AnalizadorLexico lexer(buffer.str());
    lexer.analizar();

    std::cout << "=== FASE 1: ANALISIS LEXICO ===\n";
    std::cout << "Tokens generados: " << lexer.getTokens().size() << "\n";
    std::cout << "Errores lexicos: " << lexer.getErrores().size() << "\n";
    for (const auto& err : lexer.getErrores()) {
        std::cout << "  [Error lexico linea " << err.linea << ", col " << err.columna << "] "
                  << err.mensaje << "\n";
    }

    // 3. Fase 2: Análisis Sintáctico
    AnalizadorSintactico parser(lexer.getTokens());
    parser.analizar();

    std::cout << "\n=== FASE 2: ANALISIS SINTACTICO ===\n";
    if (parser.tieneErrores()) {
        std::cout << "Errores sintacticos encontrados: " << parser.getErrores().size() << "\n";
        for (const auto& err : parser.getErrores()) {
            std::cout << "  [Error sintactico linea " << err.linea << ", col " << err.columna << "] "
                      << err.mensaje << "\n";
        }
    } else {
        parser.guardarArbolArchivo("arbol.txt");
        std::cout << "Analisis sintactico exitoso. Arbol guardado en arbol.txt\n";
    }

    return 0;
}