/*
 * main.cpp — Ejecuta las 3 fases: lexico -> sintactico -> semantico
 *
 * Uso:   analizador [archivo.c]        (por defecto: entrada.c)
 * Genera:
 *   tokens.txt          tabla de tokens (fase 1)
 *   arbol.txt           arbol de derivacion (fase 2, si no hay errores sintacticos)
 *   errores.txt         errores lexicos, sintacticos y semanticos
 *   tabla_simbolos.txt  tabla de simbolos (fase 3)
 *   interpretacion.txt  interpretacion simbolica de printf/scanf (fase 3)
 */
#include <fstream>
#include <iostream>
#include <sstream>
#include "../AnalizadorLexico/lexer.h"
#include "../AnalizadorSintactico/parser.h"
#include "semantico.h"

int main(int argc, char* argv[]) {
    std::string ruta = argc > 1 ? argv[1] : "entrada.c";
    std::ifstream archivo(ruta);
    if (!archivo.is_open()) {
        std::cerr << "Error: no se pudo abrir " << ruta << "\n";
        return 1;
    }
    std::ostringstream buffer;
    buffer << archivo.rdbuf();

    std::ofstream errores("errores.txt");
    std::cout << "Analizando " << ruta << "\n";

    // ---------------- Fase 1: lexico ----------------
    AnalizadorLexico lexer(buffer.str());
    lexer.analizar();
    lexer.guardarTokensArchivo("tokens.txt");

    std::cout << "\n=== FASE 1: ANALISIS LEXICO ===\n";
    std::cout << "Tokens generados: " << lexer.getTokens().size() << " (ver tokens.txt)\n";
    std::cout << "Errores lexicos: " << lexer.getErrores().size() << "\n";
    for (const auto& e : lexer.getErrores()) {
        std::ostringstream m;
        m << "[Linea " << e.linea << ", col " << e.columna << "] Error lexico: " << e.mensaje;
        std::cout << "  " << m.str() << "\n";
        errores << m.str() << "\n";
    }

    // ---------------- Fase 2: sintactico ----------------
    AnalizadorSintactico parser(lexer.getTokens());
    parser.analizar();

    std::cout << "\n=== FASE 2: ANALISIS SINTACTICO ===\n";
    if (parser.tieneErrores()) {
        std::cout << "Errores sintacticos: " << parser.getErrores().size() << "\n";
        for (const auto& e : parser.getErrores()) {
            std::ostringstream m;
            m << "[Linea " << e.linea << ", col " << e.columna << "] Error sintactico: " << e.mensaje;
            std::cout << "  " << m.str() << "\n";
            errores << m.str() << "\n";
        }
    } else {
        parser.guardarArbolArchivo("arbol.txt");
        std::cout << "Analisis sintactico exitoso. Arbol guardado en arbol.txt\n";
    }

    // ---------------- Fase 3: semantico ----------------
    std::cout << "\n=== FASE 3: ANALISIS SEMANTICO ===\n";
    if (!lexer.getErrores().empty() || parser.tieneErrores()) {
        std::string aviso = "No se realiza el analisis semantico: primero hay que corregir los errores lexicos y sintacticos.";
        std::cout << aviso << "\n";
        errores << aviso << "\n";
        return 1;
    }

    AnalizadorSemantico semantico;
    semantico.analizar(parser.getArbol());

    for (const auto& e : semantico.getMensajes()) {
        std::ostringstream m;
        m << "[Linea " << e.linea << ", col " << e.columna << "] "
          << (e.esAdvertencia ? "Advertencia: " : "Error semantico: ") << e.mensaje;
        std::cout << "  " << m.str() << "\n";
        errores << m.str() << "\n";
    }
    std::cout << "Errores semanticos: " << semantico.totalErrores()
              << " | Advertencias: " << semantico.totalAdvertencias() << "\n";

    std::cout << "\n--- Interpretacion simbolica de printf / scanf ---\n";
    for (const auto& linea : semantico.getInterpretacion()) std::cout << "  " << linea << "\n";

    std::cout << "\n" << semantico.tablaComoTexto();
    semantico.guardarTablaArchivo("tabla_simbolos.txt");
    semantico.guardarInterpretacionArchivo("interpretacion.txt");

    if (semantico.totalErrores() == 0) {
        std::cout << "\nEl programa es lexica, sintactica y semanticamente correcto.\n";
        if (semantico.totalAdvertencias() == 0) errores << "Sin errores.\n";
    }
    return semantico.totalErrores() > 0 ? 1 : 0;
}
