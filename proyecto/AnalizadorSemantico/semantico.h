#ifndef SEMANTICO_H
#define SEMANTICO_H

/*
 * Analizador Semantico (Fase 3)
 *
 * Recorre el arbol de derivacion que construye el AnalizadorSintactico y:
 *   - Construye la tabla de simbolos (con ambitos por bloque { ... })
 *   - Comprueba que las variables esten declaradas antes de usarse
 *   - Revisa la compatibilidad de tipos en expresiones, asignaciones y condiciones
 *   - Valida las llamadas a printf y scanf (especificadores vs. argumentos)
 *   - Reporta errores y advertencias semanticas
 *   - Interpreta printf y scanf de forma simbolica
 */

#include <string>
#include <vector>
#include "../AnalizadorSintactico/parser.h"

// Tipos de dato del subconjunto. CADENA solo existe como literal ("...").
// ERROR marca una expresion que ya tuvo un error: se propaga sin volver a
// reportarlo, para no generar errores "en cascada".
enum class TipoDato { INT, FLOAT, CHAR, BOOL, CADENA, ERROR };

// Una entrada de la tabla de simbolos
struct Simbolo {
    std::string nombre;
    TipoDato tipo;
    int nivel;                  // 0 = global, 1 = dentro de un bloque, 2 = bloque anidado...
    int linea;                  // linea de la declaracion
    int columna;
    bool inicializada = false;  // ya recibio un valor (asignacion o scanf)
    int lecturas = 0;           // cuantas veces se leyo su valor
    bool activa = true;         // false cuando el bloque donde se declaro ya se cerro
    bool avisada = false;       // para no repetir la advertencia de "uso sin valor"
};

// Un error o advertencia semantica
struct ErrorSemantico {
    std::string mensaje;
    int linea;
    int columna;
    bool esAdvertencia;
};

class AnalizadorSemantico {
public:
    // Analiza el arbol completo (normalmente parser.getArbol())
    void analizar(const NodoArbol& raiz);

    int totalErrores() const;
    int totalAdvertencias() const;
    bool tieneErrores() const { return totalErrores() > 0; }

    const std::vector<ErrorSemantico>& getMensajes() const { return mensajes; }
    const std::vector<std::string>& getInterpretacion() const { return interpretacion; }
    const std::vector<Simbolo>& getTablaSimbolos() const { return tabla; }

    std::string tablaComoTexto() const;
    void guardarTablaArchivo(const std::string& rutaSalida) const;
    void guardarInterpretacionArchivo(const std::string& rutaSalida) const;

    static std::string tipoToString(TipoDato tipo);

private:
    std::vector<Simbolo> tabla;
    int nivelActual = 0;
    std::vector<ErrorSemantico> mensajes;
    std::vector<std::string> interpretacion;

    // --- Mensajes ---
    void error(const std::string& msg, const NodoArbol& donde);
    void advertencia(const std::string& msg, const NodoArbol& donde);
    void interpretar(const std::string& texto, const NodoArbol& donde);

    // --- Tabla de simbolos ---
    Simbolo* buscar(const std::string& nombre);
    void declarar(const std::string& nombre, TipoDato tipo, const NodoArbol& hojaId);
    Simbolo* leerVariable(const NodoArbol& hojaId);
    std::string pistaAmbito(const std::string& nombre) const;
    void entrarAmbito();
    void salirAmbito();
    void cerrarNivel(int nivel);

    // --- Recorrido de sentencias ---
    void sentencias(const NodoArbol& padre);
    void sentencia(const NodoArbol& nodo);
    void declaracion(const NodoArbol& nodo);
    void asignacion(const NodoArbol& nodo);   // tambien sirve para ActualizacionFor
    void bloque(const NodoArbol& nodo);
    void ifSentencia(const NodoArbol& nodo);
    void whileSentencia(const NodoArbol& nodo);
    void forSentencia(const NodoArbol& nodo);
    void entradaSalida(const NodoArbol& nodo);

    // --- Expresiones y tipos ---
    TipoDato expresion(const NodoArbol& nodo);
    TipoDato operar(const std::string& op, TipoDato izq, TipoDato der,
                    const NodoArbol& nodoOperacion, const NodoArbol& nodoDerecho);
    void condicion(TipoDato tipo, const std::string& estructura, const NodoArbol& nodoExpr);
    void asignarTipo(Simbolo& s, TipoDato tipoExpr, const NodoArbol& donde);

    // --- printf / scanf ---
    struct Argumento {
        const NodoArbol* nodo;   // expresion, o el IDENTIFICADOR si iba con '&'
        bool conAmpersand;
    };
    void validarPrintf(const NodoArbol& nodo, const std::string& formato, const std::vector<Argumento>& args);
    void validarScanf(const NodoArbol& nodo, const std::string& formato, const std::vector<Argumento>& args);
};

#endif
