#ifndef LEXER_H
#define LEXER_H

#include <string>
#include <vector>

enum class TipoToken {
    PALABRA_RESERVADA,
    IDENTIFICADOR,
    NUM_ENTERO,
    NUM_DECIMAL,
    CADENA,
    CARACTER,
    OPERADOR,
    DELIMITADOR,
    FIN_ARCHIVO,
    ERROR_LEXICO
};

struct Token {
    TipoToken tipo;
    std::string lexema;
    int linea;
    int columna;
};

struct ErrorLexico {
    std::string mensaje;
    int linea;
    int columna;
};

class AnalizadorLexico {
public:
    explicit AnalizadorLexico(const std::string& codigoFuente);
    void analizar();

    const std::vector<Token>& getTokens() const { return tokens; }
    const std::vector<ErrorLexico>& getErrores() const { return errores; }
    void guardarTokensArchivo(const std::string& rutaSalida) const;
    static std::string tipoToString(TipoToken tipo);

private:
    std::string fuente;
    size_t pos = 0;
    int linea = 1;
    int columna = 1;

    std::vector<Token> tokens;
    std::vector<ErrorLexico> errores;

    char actual() const;
    char mirarSiguiente(size_t offset = 1) const;
    char avanzar();
    bool esFin() const;
    void saltarEspaciosYComentarios();

    static bool esPalabraReservada(const std::string& lexema);
    static bool esOperadorDoble(const std::string& op);
    static bool esOperadorSimple(char c);
    static bool esDelimitador(char c);

    void agregarError(const std::string& msg, int lin, int col);
    Token leerIdentificadorOPalabra();
    Token leerNumero();
    Token leerCadena();
    Token leerCaracter();
};

#endif