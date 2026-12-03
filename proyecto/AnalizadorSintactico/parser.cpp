#include "parser.h"
#include <fstream>
#include <iostream>

AnalizadorSintactico::AnalizadorSintactico(const std::vector<Token>& listaTokens)
    : tokens(listaTokens) {}

// --- Métodos auxiliares de control ---

Token AnalizadorSintactico::actual() const {
    if (pos >= tokens.size()) {
        return {TipoToken::FIN_ARCHIVO, "EOF", 0, 0};
    }
    return tokens[pos];
}

Token AnalizadorSintactico::mirarSiguiente(size_t offset) const {
    if (pos + offset >= tokens.size()) {
        return {TipoToken::FIN_ARCHIVO, "EOF", 0, 0};
    }
    return tokens[pos + offset];
}

Token AnalizadorSintactico::avanzar() {
    Token t = actual();
    if (!esFin()) pos++;
    return t;
}

bool AnalizadorSintactico::esFin() const {
    return pos >= tokens.size() || tokens[pos].tipo == TipoToken::FIN_ARCHIVO;
}

void AnalizadorSintactico::agregarError(const std::string& msg) {
    Token t = actual();
    errores.push_back({msg, t.linea, t.columna});
}

bool AnalizadorSintactico::coincidir(TipoToken tipoEsperado, NodoArbol& nodoPadre, const std::string& lexemaEsperado) {
    Token t = actual();
    if (t.tipo == tipoEsperado && (lexemaEsperado.empty() || t.lexema == lexemaEsperado)) {
        // [Semantico] Se guarda la linea y columna del token para los mensajes de error
        nodoPadre.hijos.push_back({AnalizadorLexico::tipoToString(t.tipo), t.lexema, {}, t.linea, t.columna});
        avanzar();
        return true;
    }

    std::string esperado = lexemaEsperado.empty()
        ? AnalizadorLexico::tipoToString(tipoEsperado)
        : "'" + lexemaEsperado + "'";
    agregarError("Se esperaba " + esperado + " y se encontro '" + t.lexema + "'");
    return false;
}

// --- Inicio del análisis ---

void AnalizadorSintactico::analizar() {
    pos = 0;
    errores.clear();
    raiz = programa();
}

NodoArbol AnalizadorSintactico::programa() {
    NodoArbol nodo{"Programa", "", {}};
    listaSentencias(nodo);
    if (!esFin()) {
        agregarError("Tokens inesperados al final del archivo: '" + actual().lexema + "'");
    }
    return nodo;
}

void AnalizadorSintactico::listaSentencias(NodoArbol& padre) {
    while (!esFin() && !(actual().tipo == TipoToken::DELIMITADOR && actual().lexema == "}")) {
        // Si el lexer dejó un ERROR_LEXICO, lo saltamos para no trabar el parser
        if (actual().tipo == TipoToken::ERROR_LEXICO) {
            agregarError("Token invalido desde el lexico: " + actual().lexema);
            avanzar();
            continue;
        }
        padre.hijos.push_back(sentencia());
        // Si hubo error en una sentencia, avanzamos hasta el siguiente ';' o '}' para seguir analizando
        if (!errores.empty() && !esFin() &&
            actual().lexema != ";" && actual().lexema != "}") {
            while (!esFin() && actual().lexema != ";" && actual().lexema != "}") {
                avanzar();
            }
            if (actual().lexema == ";") avanzar();
        }
    }
}

NodoArbol AnalizadorSintactico::sentencia() {
    Token t = actual();

    if (t.tipo == TipoToken::PALABRA_RESERVADA) {
        if (t.lexema == "int" || t.lexema == "float" || t.lexema == "char" || t.lexema == "bool") {
            return declaracion();
        }
        if (t.lexema == "if" || t.lexema == "while" || t.lexema == "for") {
            return estructuraControl();
        }
        if (t.lexema == "printf" || t.lexema == "scanf") {
            return entradaSalida();
        }
    }

    if (t.tipo == TipoToken::IDENTIFICADOR) {
        return asignacion();
    }

    if (t.tipo == TipoToken::DELIMITADOR && t.lexema == "{") {
        return bloque();
    }

    agregarError("Inicio de sentencia no valido: '" + t.lexema + "'");
    avanzar();
    return {"SentenciaInvalida", t.lexema, {}};
}

NodoArbol AnalizadorSintactico::bloque() {
    NodoArbol nodo{"Bloque", "", {}};
    coincidir(TipoToken::DELIMITADOR, nodo, "{");
    listaSentencias(nodo);
    coincidir(TipoToken::DELIMITADOR, nodo, "}");
    return nodo;
}

// --- Declaraciones y Asignaciones ---

NodoArbol AnalizadorSintactico::declaracion() {
    NodoArbol nodo{"Declaracion", "", {}};
    coincidir(TipoToken::PALABRA_RESERVADA, nodo); // int, float, char, bool
    coincidir(TipoToken::IDENTIFICADOR, nodo);

    // Inicialización opcional: = expr
    if (actual().tipo == TipoToken::OPERADOR && actual().lexema == "=") {
        coincidir(TipoToken::OPERADOR, nodo, "=");
        nodo.hijos.push_back(expr());
    }

    coincidir(TipoToken::DELIMITADOR, nodo, ";");
    return nodo;
}

NodoArbol AnalizadorSintactico::asignacion() {
    NodoArbol nodo{"Asignacion", "", {}};
    coincidir(TipoToken::IDENTIFICADOR, nodo);

    Token op = actual();
    if (op.tipo == TipoToken::OPERADOR &&
        (op.lexema == "=" || op.lexema == "+=" || op.lexema == "-=" ||
         op.lexema == "*=" || op.lexema == "/=")) {
        coincidir(TipoToken::OPERADOR, nodo);
        nodo.hijos.push_back(expr());
    } else if (op.tipo == TipoToken::OPERADOR && (op.lexema == "++" || op.lexema == "--")) {
        coincidir(TipoToken::OPERADOR, nodo);
    } else {
        agregarError("Se esperaba operador de asignacion (=, +=, -=, etc.) y se encontro '" + op.lexema + "'");
    }

    coincidir(TipoToken::DELIMITADOR, nodo, ";");
    return nodo;
}

// --- Estructuras de Control ---

NodoArbol AnalizadorSintactico::estructuraControl() {
    if (actual().lexema == "if") return ifSentencia();
    if (actual().lexema == "while") return whileSentencia();
    return forSentencia();
}

NodoArbol AnalizadorSintactico::ifSentencia() {
    NodoArbol nodo{"IfSentencia", "", {}};
    coincidir(TipoToken::PALABRA_RESERVADA, nodo, "if");
    coincidir(TipoToken::DELIMITADOR, nodo, "(");
    nodo.hijos.push_back(expr());
    coincidir(TipoToken::DELIMITADOR, nodo, ")");
    nodo.hijos.push_back(bloque());

    if (actual().tipo == TipoToken::PALABRA_RESERVADA && actual().lexema == "else") {
        coincidir(TipoToken::PALABRA_RESERVADA, nodo, "else");
        if (actual().tipo == TipoToken::PALABRA_RESERVADA && actual().lexema == "if") {
            nodo.hijos.push_back(ifSentencia());
        } else {
            nodo.hijos.push_back(bloque());
        }
    }
    return nodo;
}

NodoArbol AnalizadorSintactico::whileSentencia() {
    NodoArbol nodo{"WhileSentencia", "", {}};
    coincidir(TipoToken::PALABRA_RESERVADA, nodo, "while");
    coincidir(TipoToken::DELIMITADOR, nodo, "(");
    nodo.hijos.push_back(expr());
    coincidir(TipoToken::DELIMITADOR, nodo, ")");
    nodo.hijos.push_back(bloque());
    return nodo;
}

NodoArbol AnalizadorSintactico::forSentencia() {
    NodoArbol nodo{"ForSentencia", "", {}};
    coincidir(TipoToken::PALABRA_RESERVADA, nodo, "for");
    coincidir(TipoToken::DELIMITADOR, nodo, "(");

    // 1. Inicialización (puede ser declaración o asignación)
    if (actual().tipo == TipoToken::PALABRA_RESERVADA) {
        nodo.hijos.push_back(declaracion());
    } else {
        nodo.hijos.push_back(asignacion());
    }

    // 2. Condición
    nodo.hijos.push_back(expr());
    coincidir(TipoToken::DELIMITADOR, nodo, ";");

    // 3. Actualización (ej. i++ o i = i + 1, sin ';' al final)
    NodoArbol act{"ActualizacionFor", "", {}};
    coincidir(TipoToken::IDENTIFICADOR, act);
    if (actual().tipo == TipoToken::OPERADOR && (actual().lexema == "++" || actual().lexema == "--")) {
        coincidir(TipoToken::OPERADOR, act);
    } else if (actual().tipo == TipoToken::OPERADOR) {
        coincidir(TipoToken::OPERADOR, act);
        act.hijos.push_back(expr());
    }
    nodo.hijos.push_back(act);

    coincidir(TipoToken::DELIMITADOR, nodo, ")");
    nodo.hijos.push_back(bloque());
    return nodo;
}

// --- Entrada / Salida (printf y scanf) ---

NodoArbol AnalizadorSintactico::entradaSalida() {
    NodoArbol nodo{"EntradaSalida", "", {}};
    coincidir(TipoToken::PALABRA_RESERVADA, nodo); // printf o scanf
    coincidir(TipoToken::DELIMITADOR, nodo, "(");
    coincidir(TipoToken::CADENA, nodo);

    while (actual().tipo == TipoToken::DELIMITADOR && actual().lexema == ",") {
        coincidir(TipoToken::DELIMITADOR, nodo, ",");
        // En scanf es común usar &variable
        if (actual().tipo == TipoToken::DELIMITADOR && actual().lexema == "&") {
            coincidir(TipoToken::DELIMITADOR, nodo, "&");
            coincidir(TipoToken::IDENTIFICADOR, nodo);
        } else {
            nodo.hijos.push_back(expr());
        }
    }

    coincidir(TipoToken::DELIMITADOR, nodo, ")");
    coincidir(TipoToken::DELIMITADOR, nodo, ";");
    return nodo;
}

// --- Expresiones (Jerarquía de operadores) ---

NodoArbol AnalizadorSintactico::expr() {
    return exprOr();
}

NodoArbol AnalizadorSintactico::exprOr() {
    NodoArbol nodo = exprAnd();
    while (actual().tipo == TipoToken::OPERADOR && actual().lexema == "||") {
        NodoArbol padre{"ExprOr", "", {}};
        padre.hijos.push_back(nodo);
        coincidir(TipoToken::OPERADOR, padre, "||");
        padre.hijos.push_back(exprAnd());
        nodo = padre;
    }
    return nodo;
}

NodoArbol AnalizadorSintactico::exprAnd() {
    NodoArbol nodo = exprRel();
    while (actual().tipo == TipoToken::OPERADOR && actual().lexema == "&&") {
        NodoArbol padre{"ExprAnd", "", {}};
        padre.hijos.push_back(nodo);
        coincidir(TipoToken::OPERADOR, padre, "&&");
        padre.hijos.push_back(exprRel());
        nodo = padre;
    }
    return nodo;
}

NodoArbol AnalizadorSintactico::exprRel() {
    NodoArbol nodo = exprArit();
    while (actual().tipo == TipoToken::OPERADOR &&
          (actual().lexema == "==" || actual().lexema == "!=" ||
           actual().lexema == "<"  || actual().lexema == ">"  ||
           actual().lexema == "<=" || actual().lexema == ">=")) {
        NodoArbol padre{"ExprRel", "", {}};
        padre.hijos.push_back(nodo);
        coincidir(TipoToken::OPERADOR, padre);
        padre.hijos.push_back(exprArit());
        nodo = padre;
    }
    return nodo;
}

NodoArbol AnalizadorSintactico::exprArit() {
    NodoArbol nodo = termino();
    while (actual().tipo == TipoToken::OPERADOR &&
          (actual().lexema == "+" || actual().lexema == "-")) {
        NodoArbol padre{"ExprArit", "", {}};
        padre.hijos.push_back(nodo);
        coincidir(TipoToken::OPERADOR, padre);
        padre.hijos.push_back(termino());
        nodo = padre;
    }
    return nodo;
}

NodoArbol AnalizadorSintactico::termino() {
    NodoArbol nodo = unario();
    while (actual().tipo == TipoToken::OPERADOR &&
          (actual().lexema == "*" || actual().lexema == "/" || actual().lexema == "%")) {
        NodoArbol padre{"Termino", "", {}};
        padre.hijos.push_back(nodo);
        coincidir(TipoToken::OPERADOR, padre);
        padre.hijos.push_back(unario());
        nodo = padre;
    }
    return nodo;
}

NodoArbol AnalizadorSintactico::unario() {
    if (actual().tipo == TipoToken::OPERADOR && (actual().lexema == "!" || actual().lexema == "-")) {
        NodoArbol nodo{"Unario", "", {}};
        coincidir(TipoToken::OPERADOR, nodo);
        nodo.hijos.push_back(unario());
        return nodo;
    }
    return factor();
}

NodoArbol AnalizadorSintactico::factor() {
    Token t = actual();
    NodoArbol nodo{"Factor", "", {}};

    if (t.tipo == TipoToken::IDENTIFICADOR ||
        t.tipo == TipoToken::NUM_ENTERO ||
        t.tipo == TipoToken::NUM_DECIMAL ||
        t.tipo == TipoToken::CARACTER ||
        t.tipo == TipoToken::CADENA) {
        coincidir(t.tipo, nodo);
        return nodo;
    }

    if (t.tipo == TipoToken::PALABRA_RESERVADA && (t.lexema == "true" || t.lexema == "false")) {
        coincidir(TipoToken::PALABRA_RESERVADA, nodo);
        return nodo;
    }

    if (t.tipo == TipoToken::DELIMITADOR && t.lexema == "(") {
        coincidir(TipoToken::DELIMITADOR, nodo, "(");
        nodo.hijos.push_back(expr());
        coincidir(TipoToken::DELIMITADOR, nodo, ")");
        return nodo;
    }

    agregarError("Factor inesperado: '" + t.lexema + "'");
    avanzar();
    return nodo;
}

// --- Escritura del Árbol de Derivación en arbol.txt ---

void AnalizadorSintactico::escribirNodo(std::ofstream& out, const NodoArbol& nodo, int nivel) const {
    for (int i = 0; i < nivel; ++i) {
        out << "  ";
    }
    if (nodo.lexema.empty()) {
        out << "[" << nodo.etiqueta << "]\n";
    } else {
        out << nodo.etiqueta << ": " << nodo.lexema << "\n";
    }
    for (const auto& hijo : nodo.hijos) {
        escribirNodo(out, hijo, nivel + 1);
    }
}

void AnalizadorSintactico::guardarArbolArchivo(const std::string& rutaSalida) const {
    std::ofstream out(rutaSalida);
    if (!out.is_open()) return;
    escribirNodo(out, raiz, 0);
}