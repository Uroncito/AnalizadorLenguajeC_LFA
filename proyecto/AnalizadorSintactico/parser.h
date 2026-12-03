#ifndef PARSER_H
#define PARSER_H

#include <string>
#include <vector>
#include "../AnalizadorLexico/lexer.h"

// Representa cada nodo del Árbol de Derivación Sintáctica
struct NodoArbol {
    std::string etiqueta;          // Nombre de la regla (ej. "Declaracion") o tipo de token
    std::string lexema;            // Texto real si es una hoja (ej. "precio", "25"), vacío si es regla
    std::vector<NodoArbol> hijos;  // Nodos hijos
    int linea = 0;                 // [Semantico] Linea del token (solo en hojas; 0 en reglas)
    int columna = 0;               // [Semantico] Columna del token
};

// Representa un error sintáctico detectado
struct ErrorSintactico {
    std::string mensaje;
    int linea;
    int columna;
};

class AnalizadorSintactico {
public:
    // Constructor: recibe el vector de tokens generado por el AnalizadorLexico
    explicit AnalizadorSintactico(const std::vector<Token>& listaTokens);

    // Inicia el análisis sintáctico desde el símbolo inicial (Programa)
    void analizar();

    // Métodos para consultar resultados y guardar el árbol
    bool tieneErrores() const { return !errores.empty(); }
    const std::vector<ErrorSintactico>& getErrores() const { return errores; }
    const NodoArbol& getArbol() const { return raiz; }
    void guardarArbolArchivo(const std::string& rutaSalida) const;

private:
    std::vector<Token> tokens;
    size_t pos = 0;
    std::vector<ErrorSintactico> errores;
    NodoArbol raiz;

    // --- Métodos auxiliares de control ---
    Token actual() const;
    Token mirarSiguiente(size_t offset = 1) const;
    Token avanzar();
    bool esFin() const;
    void agregarError(const std::string& msg);

    // Verifica que el token actual coincida con el esperado y lo consume
    bool coincidir(TipoToken tipoEsperado, NodoArbol& nodoPadre, const std::string& lexemaEsperado = "");

    // --- Métodos de la Gramática Libre de Contexto (GLC) ---
    NodoArbol programa();
    void listaSentencias(NodoArbol& padre);
    NodoArbol sentencia();
    NodoArbol bloque();

    NodoArbol declaracion();
    NodoArbol asignacion();
    NodoArbol estructuraControl();
    NodoArbol ifSentencia();
    NodoArbol whileSentencia();
    NodoArbol forSentencia();
    NodoArbol entradaSalida();

    // Jerarquía de expresiones (de menor a mayor precedencia)
    NodoArbol expr();
    NodoArbol exprOr();
    NodoArbol exprAnd();
    NodoArbol exprRel();
    NodoArbol exprArit();
    NodoArbol termino();
    NodoArbol unario();
    NodoArbol factor();

    // Función recursiva auxiliar para escribir el árbol en arbol.txt
    void escribirNodo(std::ofstream& out, const NodoArbol& nodo, int nivel) const;
};

#endif