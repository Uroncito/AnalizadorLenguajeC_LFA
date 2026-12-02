#include "lexer.h"
#include <cctype>
#include <fstream>
#include <iomanip>
#include <unordered_set>

AnalizadorLexico::AnalizadorLexico(const std::string& codigoFuente)
    : fuente(codigoFuente) {}

char AnalizadorLexico::actual() const {
    return esFin() ? '\0' : fuente[pos];
}

char AnalizadorLexico::mirarSiguiente(size_t offset) const {
    if (pos + offset >= fuente.size()) return '\0';
    return fuente[pos + offset];
}

char AnalizadorLexico::avanzar() {
    if (esFin()) return '\0';
    char c = fuente[pos++];
    if (c == '\n') {
        linea++;
        columna = 1;
    } else {
        columna++;
    }
    return c;
}

bool AnalizadorLexico::esFin() const {
    return pos >= fuente.size();
}

void AnalizadorLexico::agregarError(const std::string& msg, int lin, int col) {
    errores.push_back({msg, lin, col});
    tokens.push_back({TipoToken::ERROR_LEXICO, msg, lin, col});
}

void AnalizadorLexico::saltarEspaciosYComentarios() {
    while (!esFin()) {
        char c = actual();
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            avanzar();
        } else if (c == '/' && mirarSiguiente() == '/') {
            while (!esFin() && actual() != '\n') {
                avanzar();
            }
        } else if (c == '/' && mirarSiguiente() == '*') {
            int linInicio = linea;
            int colInicio = columna;
            avanzar();
            avanzar();
            bool cerrado = false;
            while (!esFin()) {
                if (actual() == '*' && mirarSiguiente() == '/') {
                    avanzar();
                    avanzar();
                    cerrado = true;
                    break;
                }
                avanzar();
            }
            if (!cerrado) {
                agregarError("Comentario multilinea sin cerrar", linInicio, colInicio);
            }
        } else {
            break;
        }
    }
}

bool AnalizadorLexico::esPalabraReservada(const std::string& lexema) {
    static const std::unordered_set<std::string> reservadas = {
        "int", "float", "char", "bool",
        "if", "else", "while", "for",
        "printf", "scanf", "true", "false"
    };
    return reservadas.find(lexema) != reservadas.end();
}

bool AnalizadorLexico::esOperadorDoble(const std::string& op) {
    return op == "==" || op == "!=" || op == ">=" || op == "<=" ||
           op == "&&" || op == "||" || op == "+=" || op == "-=" ||
           op == "*=" || op == "/=" || op == "++" || op == "--";
}

bool AnalizadorLexico::esOperadorSimple(char c) {
    return c == '=' || c == '+' || c == '-' || c == '*' ||
           c == '/' || c == '>' || c == '<' || c == '!' || c == '%';
}

bool AnalizadorLexico::esDelimitador(char c) {
    return c == '(' || c == ')' || c == '{' || c == '}' ||
           c == ';' || c == ',' || c == '&';
}

Token AnalizadorLexico::leerIdentificadorOPalabra() {
    int linInicio = linea;
    int colInicio = columna;
    std::string lexema;

    while (!esFin() && (std::isalnum(static_cast<unsigned char>(actual())) || actual() == '_')) {
        lexema += avanzar();
    }

    TipoToken tipo = esPalabraReservada(lexema)
        ? TipoToken::PALABRA_RESERVADA
        : TipoToken::IDENTIFICADOR;

    return {tipo, lexema, linInicio, colInicio};
}

Token AnalizadorLexico::leerNumero() {
    int linInicio = linea;
    int colInicio = columna;
    std::string lexema;
    bool tienePunto = false;

    while (!esFin() && std::isdigit(static_cast<unsigned char>(actual()))) {
        lexema += avanzar();
    }

    if (!esFin() && actual() == '.' && std::isdigit(static_cast<unsigned char>(mirarSiguiente()))) {
        tienePunto = true;
        lexema += avanzar();
        while (!esFin() && std::isdigit(static_cast<unsigned char>(actual()))) {
            lexema += avanzar();
        }
    }

    TipoToken tipo = tienePunto ? TipoToken::NUM_DECIMAL : TipoToken::NUM_ENTERO;
    return {tipo, lexema, linInicio, colInicio};
}

Token AnalizadorLexico::leerCadena() {
    int linInicio = linea;
    int colInicio = columna;
    std::string lexema;

    lexema += avanzar();
    bool cerrada = false;

    while (!esFin()) {
        char c = actual();
        if (c == '\n') {
            break;
        }
        if (c == '\\' && mirarSiguiente() != '\0') {
            lexema += avanzar();
            lexema += avanzar();
            continue;
        }
        if (c == '"') {
            lexema += avanzar();
            cerrada = true;
            break;
        }
        lexema += avanzar();
    }

    if (!cerrada) {
        std::string msg = "Cadena sin cerrar: " + lexema;
        agregarError(msg, linInicio, colInicio);
        return {TipoToken::ERROR_LEXICO, msg, linInicio, colInicio};
    }

    return {TipoToken::CADENA, lexema, linInicio, colInicio};
}

Token AnalizadorLexico::leerCaracter() {
    int linInicio = linea;
    int colInicio = columna;
    std::string lexema;

    lexema += avanzar();
    if (esFin() || actual() == '\n' || actual() == '\'') {
        std::string msg = "Literal caracter invalido o sin cerrar";
        agregarError(msg, linInicio, colInicio);
        if (!esFin() && actual() == '\'') avanzar();
        return {TipoToken::ERROR_LEXICO, msg, linInicio, colInicio};
    }

    if (actual() == '\\' && mirarSiguiente() != '\0') {
        lexema += avanzar();
        lexema += avanzar();
    } else {
        lexema += avanzar();
    }

    if (esFin() || actual() != '\'') {
        std::string msg = "Literal caracter mal formado o sin cerrar";
        agregarError(msg, linInicio, colInicio);
        return {TipoToken::ERROR_LEXICO, msg, linInicio, colInicio};
    }

    lexema += avanzar();
    return {TipoToken::CARACTER, lexema, linInicio, colInicio};
}

void AnalizadorLexico::analizar() {
    tokens.clear();
    errores.clear();

    while (!esFin()) {
        saltarEspaciosYComentarios();
        if (esFin()) break;

        int linInicio = linea;
        int colInicio = columna;
        char c = actual();

        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            tokens.push_back(leerIdentificadorOPalabra());
        } else if (std::isdigit(static_cast<unsigned char>(c))) {
            tokens.push_back(leerNumero());
        } else if (c == '"') {
            Token t = leerCadena();
            if (t.tipo == TipoToken::CADENA) {
                tokens.push_back(t);
            }
        } else if (c == '\'') {
            Token t = leerCaracter();
            if (t.tipo == TipoToken::CARACTER) {
                tokens.push_back(t);
            }
        } else {
            std::string par;
            par += c;
            par += mirarSiguiente();
            if (esOperadorDoble(par)) {
                avanzar();
                avanzar();
                tokens.push_back({TipoToken::OPERADOR, par, linInicio, colInicio});
            } else if (esOperadorSimple(c)) {
                avanzar();
                tokens.push_back({TipoToken::OPERADOR, std::string(1, c), linInicio, colInicio});
            } else if (esDelimitador(c)) {
                avanzar();
                tokens.push_back({TipoToken::DELIMITADOR, std::string(1, c), linInicio, colInicio});
            } else {
                avanzar();
                std::string msg = std::string("Caracter no reconocido: '") + c + "'";
                agregarError(msg, linInicio, colInicio);
            }
        }
    }

    tokens.push_back({TipoToken::FIN_ARCHIVO, "EOF", linea, columna});
}

std::string AnalizadorLexico::tipoToString(TipoToken tipo) {
    switch (tipo) {
        case TipoToken::PALABRA_RESERVADA: return "PALABRA_RESERVADA";
        case TipoToken::IDENTIFICADOR:    return "IDENTIFICADOR";
        case TipoToken::NUM_ENTERO:       return "NUM_ENTERO";
        case TipoToken::NUM_DECIMAL:      return "NUM_DECIMAL";
        case TipoToken::CADENA:           return "CADENA";
        case TipoToken::CARACTER:         return "CARACTER";
        case TipoToken::OPERADOR:         return "OPERADOR";
        case TipoToken::DELIMITADOR:      return "DELIMITADOR";
        case TipoToken::FIN_ARCHIVO:      return "FIN_ARCHIVO";
        case TipoToken::ERROR_LEXICO:     return "ERROR_LEXICO";
        default:                          return "DESCONOCIDO";
    }
}

void AnalizadorLexico::guardarTokensArchivo(const std::string& rutaSalida) const {
    std::ofstream out(rutaSalida);
    if (!out.is_open()) return;

    out << std::left
        << std::setw(8)  << "LINEA"
        << std::setw(10) << "COLUMNA"
        << std::setw(22) << "TIPO"
        << "LEXEMA\n";
    out << std::string(60, '-') << "\n";

    for (const auto& t : tokens) {
        out << std::left
            << std::setw(8)  << t.linea
            << std::setw(10) << t.columna
            << std::setw(22) << tipoToString(t.tipo)
            << t.lexema << "\n";
    }
}