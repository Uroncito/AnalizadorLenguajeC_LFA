#include "semantico.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>

/*
 * REGLAS DE TIPOS DEL SUBCONJUNTO (decisiones de diseno)
 *
 *   Aritmeticos  + - * /   : solo int y float. int op int = int; si hay un float, el resultado es float.
 *   Modulo       %         : solo int.
 *   Menos unario -x        : int o float (conserva el tipo).
 *   Relacionales < > <= >= : operandos numericos -> bool.
 *   Igualdad     == !=     : dos numericos, o dos del mismo tipo -> bool (las cadenas no se comparan).
 *   Logicos      && || !   : solo bool -> bool.
 *   Asignacion   =         : mismo tipo; float <- int se permite (promocion);
 *                            int <- float se permite con ADVERTENCIA (se pierden decimales);
 *                            cualquier otra combinacion es ERROR.
 *   Combinadas   += -= *= /=: la variable debe ser int o float.
 *   Incremento   ++ --     : la variable debe ser int o float.
 *   Condiciones (if/while/for): deben ser bool; int se acepta con ADVERTENCIA.
 *   printf: %d/%i -> int (o bool, que se imprime como 0/1), %f -> float, %c -> char, %s -> cadena literal.
 *   scanf : %d -> int, %f -> float, %c -> char; cada argumento debe ser &variable. No se puede leer un bool.
 */

namespace {

// ======================= Utilidades sobre el arbol =======================

const std::set<std::string> ETIQUETAS_EXPRESION = {
    "ExprOr", "ExprAnd", "ExprRel", "ExprArit", "Termino", "Unario", "Factor"
};

bool esExpresion(const NodoArbol& n) {
    return ETIQUETAS_EXPRESION.count(n.etiqueta) > 0;
}

// Una hoja es un token (no tiene hijos y si tiene lexema)
bool esHoja(const NodoArbol& n) {
    return n.hijos.empty() && !n.lexema.empty() && n.etiqueta != "SentenciaInvalida";
}

// Primer hijo con cierta etiqueta (p. ej. "IDENTIFICADOR")
const NodoArbol* hijo(const NodoArbol& n, const std::string& etiqueta) {
    for (const auto& h : n.hijos)
        if (h.etiqueta == etiqueta) return &h;
    return nullptr;
}

// Primer hijo que sea una expresion
const NodoArbol* primeraExpresion(const NodoArbol& n) {
    for (const auto& h : n.hijos)
        if (esExpresion(h)) return &h;
    return nullptr;
}

// Linea y columna del primer token que aparece dentro del nodo
bool posicion(const NodoArbol& n, int& linea, int& columna) {
    if (n.linea > 0) { linea = n.linea; columna = n.columna; return true; }
    for (const auto& h : n.hijos)
        if (posicion(h, linea, columna)) return true;
    return false;
}

// Reconstruye el texto de un nodo juntando sus tokens: "a + b * 2"
void juntarHojas(const NodoArbol& n, std::string& out) {
    if (n.etiqueta == "Unario" && n.hijos.size() == 2) {   // "-b", "!activo" sin espacio
        juntarHojas(n.hijos[0], out);
        std::string operando;
        juntarHojas(n.hijos[1], operando);
        out += operando;
        return;
    }
    if (n.hijos.empty()) {
        if (n.lexema.empty() || n.lexema == ";") return;
        bool sinEspacio = out.empty() || out.back() == '(' || n.lexema == ")" ||
                          out.back() == '!' || out.back() == '&';   // "(a)", "!activo", "&x"
        if (!sinEspacio) out += ' ';
        out += n.lexema;
        return;
    }
    for (const auto& h : n.hijos) juntarHojas(h, out);
}

std::string textoDe(const NodoArbol& n) {
    std::string s;
    juntarHojas(n, s);
    return s;
}

// Factor que es solo un literal 0 o 0.0 (para detectar division entre cero)
bool esCeroLiteral(const NodoArbol& n) {
    if (n.etiqueta != "Factor" || n.hijos.size() != 1) return false;
    const NodoArbol& h = n.hijos[0];
    if (h.etiqueta != "NUM_ENTERO" && h.etiqueta != "NUM_DECIMAL") return false;
    return std::stod(h.lexema) == 0.0;
}

// Factor que es solo un identificador (para el mensaje de scanf sin '&')
bool esSoloIdentificador(const NodoArbol& n) {
    return n.etiqueta == "Factor" && n.hijos.size() == 1 && n.hijos[0].etiqueta == "IDENTIFICADOR";
}

bool esNumerico(TipoDato t) { return t == TipoDato::INT || t == TipoDato::FLOAT; }

TipoDato tipoDesdePalabra(const std::string& lexema) {
    if (lexema == "int")   return TipoDato::INT;
    if (lexema == "float") return TipoDato::FLOAT;
    if (lexema == "char")  return TipoDato::CHAR;
    if (lexema == "bool")  return TipoDato::BOOL;
    return TipoDato::ERROR;
}

// ======================= Cadenas de formato =======================

struct Especificador {
    std::string texto;  // tal cual aparece: "%d", "%.2f", ...
    char conv;          // letra de conversion: 'd', 'f', 'c', 's', ...
    bool largo;         // llevaba el modificador 'l' (%ld, %lf)
    TipoDato tipo;      // tipo que espera; ERROR si no es valido
};

std::string quitarComillas(const std::string& s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"')
        return s.substr(1, s.size() - 2);
    return s;
}

// Extrae los especificadores (%d, %f, ...) de la cadena. "%%" no cuenta.
std::vector<Especificador> leerEspecificadores(const std::string& fmt) {
    std::vector<Especificador> lista;
    for (size_t i = 0; i < fmt.size(); i++) {
        if (fmt[i] != '%') continue;
        if (i + 1 < fmt.size() && fmt[i + 1] == '%') { i++; continue; }

        size_t inicio = i++;
        while (i < fmt.size() && std::strchr("-+ #0", fmt[i])) i++;                                   // banderas
        while (i < fmt.size() && (std::isdigit(static_cast<unsigned char>(fmt[i])) || fmt[i] == '.')) i++; // ancho
        bool largo = false;
        if (i < fmt.size() && fmt[i] == 'l') { largo = true; i++; }

        Especificador e;
        e.conv = i < fmt.size() ? fmt[i] : '\0';
        e.largo = largo;
        e.texto = fmt.substr(inicio, i - inicio + (i < fmt.size() ? 1 : 0));
        switch (e.conv) {
            case 'd': case 'i': e.tipo = TipoDato::INT;    break;
            case 'f':           e.tipo = TipoDato::FLOAT;  break;
            case 'c':           e.tipo = TipoDato::CHAR;   break;
            case 's':           e.tipo = TipoDato::CADENA; break;
            default:            e.tipo = TipoDato::ERROR;  break;
        }
        lista.push_back(e);
    }
    return lista;
}

// Cambia cada especificador por su "marca" (<edad:int>) para la interpretacion simbolica
std::string construirSalida(const std::string& fmt, const std::vector<std::string>& marcas) {
    std::string out;
    size_t usados = 0;
    for (size_t i = 0; i < fmt.size(); i++) {
        if (fmt[i] == '%' && i + 1 < fmt.size() && fmt[i + 1] == '%') { out += '%'; i++; continue; }
        if (fmt[i] == '%') {
            i++;
            while (i < fmt.size() && !std::isalpha(static_cast<unsigned char>(fmt[i]))) i++;
            if (i < fmt.size() && fmt[i] == 'l') i++;
            out += usados < marcas.size() ? marcas[usados] : "<?>";
            usados++;
            continue;
        }
        out += fmt[i];
    }
    return out;
}

// Valor a mostrar en la interpretacion: el literal mismo, o <expresion:tipo>
std::string marcaDe(const NodoArbol& expr, TipoDato tipo) {
    if (expr.etiqueta == "Factor" && expr.hijos.size() == 1) {
        const NodoArbol& h = expr.hijos[0];
        if (h.etiqueta == "NUM_ENTERO" || h.etiqueta == "NUM_DECIMAL") return h.lexema;
        if (h.etiqueta == "CADENA") return quitarComillas(h.lexema);
        if (h.etiqueta == "CARACTER" && h.lexema.size() >= 3) return h.lexema.substr(1, h.lexema.size() - 2);
    }
    return "<" + textoDe(expr) + ":" + AnalizadorSemantico::tipoToString(tipo) + ">";
}

} // namespace

// ======================= Publico =======================

std::string AnalizadorSemantico::tipoToString(TipoDato tipo) {
    switch (tipo) {
        case TipoDato::INT:    return "int";
        case TipoDato::FLOAT:  return "float";
        case TipoDato::CHAR:   return "char";
        case TipoDato::BOOL:   return "bool";
        case TipoDato::CADENA: return "cadena";
        default:               return "<error>";
    }
}

void AnalizadorSemantico::analizar(const NodoArbol& raiz) {
    tabla.clear();
    mensajes.clear();
    interpretacion.clear();
    nivelActual = 0;

    sentencias(raiz);
    cerrarNivel(0);   // avisa de variables globales que nunca se usaron

    // Ordena los mensajes por linea y columna (las advertencias de "nunca se usa"
    // se generan al cerrar cada bloque, despues de las demas)
    std::stable_sort(mensajes.begin(), mensajes.end(),
        [](const ErrorSemantico& a, const ErrorSemantico& b) {
            return a.linea != b.linea ? a.linea < b.linea : a.columna < b.columna;
        });
}

int AnalizadorSemantico::totalErrores() const {
    return static_cast<int>(std::count_if(mensajes.begin(), mensajes.end(),
        [](const ErrorSemantico& e) { return !e.esAdvertencia; }));
}

int AnalizadorSemantico::totalAdvertencias() const {
    return static_cast<int>(mensajes.size()) - totalErrores();
}

std::string AnalizadorSemantico::tablaComoTexto() const {
    std::ostringstream out;
    out << "=================== TABLA DE SIMBOLOS ===================\n";
    out << std::left << std::setw(14) << "Nombre" << std::setw(8) << "Tipo" << std::setw(11) << "Ambito"
        << std::setw(7) << "Linea" << std::setw(14) << "Inicializada" << "Lecturas\n";
    out << std::string(62, '-') << "\n";
    for (const auto& s : tabla) {
        std::string ambito = s.nivel == 0 ? "global" : "bloque " + std::to_string(s.nivel);
        out << std::left << std::setw(14) << s.nombre << std::setw(8) << tipoToString(s.tipo)
            << std::setw(11) << ambito << std::setw(7) << s.linea
            << std::setw(14) << (s.inicializada ? "si" : "no") << s.lecturas << "\n";
    }
    out << std::string(62, '=') << "\n";
    return out.str();
}

void AnalizadorSemantico::guardarTablaArchivo(const std::string& rutaSalida) const {
    std::ofstream out(rutaSalida);
    if (out.is_open()) out << tablaComoTexto();
}

void AnalizadorSemantico::guardarInterpretacionArchivo(const std::string& rutaSalida) const {
    std::ofstream out(rutaSalida);
    if (!out.is_open()) return;
    for (const auto& linea : interpretacion) out << linea << "\n";
}

// ======================= Mensajes =======================

void AnalizadorSemantico::error(const std::string& msg, const NodoArbol& donde) {
    int lin = 0, col = 0;
    posicion(donde, lin, col);
    mensajes.push_back({msg, lin, col, false});
}

void AnalizadorSemantico::advertencia(const std::string& msg, const NodoArbol& donde) {
    int lin = 0, col = 0;
    posicion(donde, lin, col);
    mensajes.push_back({msg, lin, col, true});
}

void AnalizadorSemantico::interpretar(const std::string& texto, const NodoArbol& donde) {
    int lin = 0, col = 0;
    posicion(donde, lin, col);
    interpretacion.push_back("[Linea " + std::to_string(lin) + "] " + texto);
}

// ======================= Tabla de simbolos =======================

// Busca la variable visible mas interna con ese nombre (respeta los ambitos)
Simbolo* AnalizadorSemantico::buscar(const std::string& nombre) {
    for (auto it = tabla.rbegin(); it != tabla.rend(); ++it)
        if (it->activa && it->nombre == nombre) return &*it;
    return nullptr;
}

// Si la variable existio pero su bloque ya se cerro, explica por que ya no se ve
std::string AnalizadorSemantico::pistaAmbito(const std::string& nombre) const {
    for (auto it = tabla.rbegin(); it != tabla.rend(); ++it)
        if (!it->activa && it->nombre == nombre)
            return " (solo existia dentro del bloque donde se declaro, en la linea " +
                   std::to_string(it->linea) + ")";
    return "";
}

void AnalizadorSemantico::declarar(const std::string& nombre, TipoDato tipo, const NodoArbol& hojaId) {
    Simbolo* previo = buscar(nombre);
    if (previo && previo->nivel == nivelActual) {
        error("la variable '" + nombre + "' ya fue declarada en la linea " + std::to_string(previo->linea), hojaId);
        return;
    }
    if (previo)
        advertencia("'" + nombre + "' oculta a la variable del mismo nombre declarada en la linea " +
                    std::to_string(previo->linea), hojaId);

    Simbolo s;
    s.nombre = nombre;
    s.tipo = tipo;
    s.nivel = nivelActual;
    s.linea = hojaId.linea;
    s.columna = hojaId.columna;
    tabla.push_back(s);
}

// Lee el valor de una variable: verifica que este declarada y que ya tenga valor
Simbolo* AnalizadorSemantico::leerVariable(const NodoArbol& hojaId) {
    Simbolo* s = buscar(hojaId.lexema);
    if (!s) {
        error("la variable '" + hojaId.lexema + "' no ha sido declarada" + pistaAmbito(hojaId.lexema), hojaId);
        return nullptr;
    }
    s->lecturas++;
    if (!s->inicializada && !s->avisada) {
        advertencia("se usa '" + s->nombre + "' antes de asignarle un valor", hojaId);
        s->avisada = true;
    }
    return s;
}

void AnalizadorSemantico::entrarAmbito() { nivelActual++; }

void AnalizadorSemantico::salirAmbito() {
    cerrarNivel(nivelActual);
    if (nivelActual > 0) nivelActual--;
}

// Desactiva las variables del nivel y avisa de las que nunca se leyeron
void AnalizadorSemantico::cerrarNivel(int nivel) {
    for (auto& s : tabla) {
        if (s.activa && s.nivel == nivel) {
            if (s.lecturas == 0)
                mensajes.push_back({"la variable '" + s.nombre + "' se declaro pero su valor nunca se usa",
                                    s.linea, s.columna, true});
            s.activa = false;
        }
    }
}

// ======================= Sentencias =======================

void AnalizadorSemantico::sentencias(const NodoArbol& padre) {
    for (const auto& h : padre.hijos)
        if (!esHoja(h)) sentencia(h);
}

void AnalizadorSemantico::sentencia(const NodoArbol& nodo) {
    const std::string& e = nodo.etiqueta;
    if      (e == "Declaracion")    declaracion(nodo);
    else if (e == "Asignacion")     asignacion(nodo);
    else if (e == "IfSentencia")    ifSentencia(nodo);
    else if (e == "WhileSentencia") whileSentencia(nodo);
    else if (e == "ForSentencia")   forSentencia(nodo);
    else if (e == "EntradaSalida")  entradaSalida(nodo);
    else if (e == "Bloque")         bloque(nodo);
}

// Declaracion -> Tipo id | Tipo id = Expr
void AnalizadorSemantico::declaracion(const NodoArbol& nodo) {
    const NodoArbol* hojaTipo = hijo(nodo, "PALABRA_RESERVADA");
    const NodoArbol* hojaId = hijo(nodo, "IDENTIFICADOR");
    const NodoArbol* expr = primeraExpresion(nodo);
    if (!hojaTipo || !hojaId) return;

    TipoDato tipoExpr = expr ? expresion(*expr) : TipoDato::ERROR;
    declarar(hojaId->lexema, tipoDesdePalabra(hojaTipo->lexema), *hojaId);

    if (expr) {
        Simbolo* s = buscar(hojaId->lexema);
        if (s) {
            s->inicializada = true;
            asignarTipo(*s, tipoExpr, *expr);
        }
    }
}

// Asignacion -> id = Expr | id += Expr | id -= Expr | id *= Expr | id /= Expr | id ++ | id --
// (ActualizacionFor tiene la misma forma, sin ';')
void AnalizadorSemantico::asignacion(const NodoArbol& nodo) {
    const NodoArbol* hojaId = hijo(nodo, "IDENTIFICADOR");
    const NodoArbol* hojaOp = hijo(nodo, "OPERADOR");
    const NodoArbol* expr = primeraExpresion(nodo);
    if (!hojaId || !hojaOp) return;
    const std::string& op = hojaOp->lexema;
    const std::string& nombre = hojaId->lexema;

    // x = expr
    if (op == "=") {
        TipoDato tipoExpr = expr ? expresion(*expr) : TipoDato::ERROR;
        Simbolo* s = buscar(nombre);
        if (!s) {
            error("no se puede asignar a '" + nombre + "' porque no ha sido declarada" + pistaAmbito(nombre), *hojaId);
            return;
        }
        s->inicializada = true;
        if (expr) asignarTipo(*s, tipoExpr, *expr);
        return;
    }

    // x++  x--
    if (op == "++" || op == "--") {
        Simbolo* s = leerVariable(*hojaId);
        if (!s) return;
        if (!esNumerico(s->tipo))
            error("el operador '" + op + "' solo se aplica a variables int o float, pero '" + nombre +
                  "' es " + tipoToString(s->tipo), *hojaOp);
        s->inicializada = true;
        return;
    }

    // x += expr   x -= expr   x *= expr   x /= expr   (x = x op expr)
    Simbolo* s = leerVariable(*hojaId);
    TipoDato tipoExpr = expr ? expresion(*expr) : TipoDato::ERROR;
    if (!s) return;
    s->inicializada = true;
    if (!esNumerico(s->tipo)) {
        error("el operador '" + op + "' requiere una variable int o float, pero '" + nombre + "' es " +
              tipoToString(s->tipo), *hojaOp);
        return;
    }
    if (!expr) return;
    TipoDato resultado = operar(op.substr(0, 1), s->tipo, tipoExpr, nodo, *expr);
    asignarTipo(*s, resultado, nodo);
}

void AnalizadorSemantico::bloque(const NodoArbol& nodo) {
    entrarAmbito();
    sentencias(nodo);
    salirAmbito();
}

void AnalizadorSemantico::ifSentencia(const NodoArbol& nodo) {
    if (const NodoArbol* expr = primeraExpresion(nodo))
        condicion(expresion(*expr), "if", *expr);
    for (const auto& h : nodo.hijos) {
        if (h.etiqueta == "Bloque") bloque(h);
        else if (h.etiqueta == "IfSentencia") ifSentencia(h);   // else if
    }
}

void AnalizadorSemantico::whileSentencia(const NodoArbol& nodo) {
    if (const NodoArbol* expr = primeraExpresion(nodo))
        condicion(expresion(*expr), "while", *expr);
    if (const NodoArbol* b = hijo(nodo, "Bloque")) bloque(*b);
}

// for ( Declaracion|Asignacion  Expr ;  ActualizacionFor ) Bloque
void AnalizadorSemantico::forSentencia(const NodoArbol& nodo) {
    entrarAmbito();   // una variable declarada en el for solo existe dentro del for
    for (const auto& h : nodo.hijos) {
        if      (h.etiqueta == "Declaracion")      declaracion(h);
        else if (h.etiqueta == "Asignacion")       asignacion(h);
        else if (esExpresion(h))                   condicion(expresion(h), "for", h);
        else if (h.etiqueta == "ActualizacionFor") asignacion(h);
        else if (h.etiqueta == "Bloque")           bloque(h);
    }
    salirAmbito();
}

// printf ( cadena {, Expr} )   |   scanf ( cadena {, & id} )
void AnalizadorSemantico::entradaSalida(const NodoArbol& nodo) {
    if (nodo.hijos.empty()) return;
    const std::string& funcion = nodo.hijos[0].lexema;
    const NodoArbol* cadena = hijo(nodo, "CADENA");
    if (!cadena) return;

    std::vector<Argumento> args;
    bool despuesDeCadena = false, ampersand = false;
    for (const auto& h : nodo.hijos) {
        if (&h == cadena) { despuesDeCadena = true; continue; }
        if (!despuesDeCadena) continue;
        if (esHoja(h)) {
            if (h.lexema == "&") ampersand = true;
            else if (h.etiqueta == "IDENTIFICADOR" && ampersand) { args.push_back({&h, true}); ampersand = false; }
        } else if (esExpresion(h)) {
            args.push_back({&h, false});
        }
    }

    if (funcion == "printf") validarPrintf(nodo, cadena->lexema, args);
    else                     validarScanf(nodo, cadena->lexema, args);
}

// ======================= Expresiones =======================

TipoDato AnalizadorSemantico::expresion(const NodoArbol& nodo) {
    // Factor -> id | num | car | cadena | true | false | ( Expr )
    if (nodo.etiqueta == "Factor") {
        if (nodo.hijos.size() == 1) {
            const NodoArbol& h = nodo.hijos[0];
            if (h.etiqueta == "IDENTIFICADOR") {
                Simbolo* s = leerVariable(h);
                return s ? s->tipo : TipoDato::ERROR;
            }
            if (h.etiqueta == "NUM_ENTERO")        return TipoDato::INT;
            if (h.etiqueta == "NUM_DECIMAL")       return TipoDato::FLOAT;
            if (h.etiqueta == "CARACTER")          return TipoDato::CHAR;
            if (h.etiqueta == "CADENA")            return TipoDato::CADENA;
            if (h.etiqueta == "PALABRA_RESERVADA") return TipoDato::BOOL;   // true / false
            return TipoDato::ERROR;
        }
        const NodoArbol* interior = primeraExpresion(nodo);
        return interior ? expresion(*interior) : TipoDato::ERROR;
    }

    // Unario -> ! Unario | - Unario
    if (nodo.etiqueta == "Unario") {
        if (nodo.hijos.size() < 2) return TipoDato::ERROR;
        const std::string& op = nodo.hijos[0].lexema;
        TipoDato t = expresion(nodo.hijos[1]);
        if (t == TipoDato::ERROR) return TipoDato::ERROR;
        if (op == "!") {
            if (t == TipoDato::BOOL) return TipoDato::BOOL;
            error("en '" + textoDe(nodo) + "': el operador '!' requiere un bool, pero recibio " + tipoToString(t), nodo);
            return TipoDato::ERROR;
        }
        if (esNumerico(t)) return t;   // menos unario
        error("en '" + textoDe(nodo) + "': el operador '-' requiere un int o float, pero recibio " + tipoToString(t), nodo);
        return TipoDato::ERROR;
    }

    // Operaciones binarias: [izquierda, OPERADOR, derecha]
    if (nodo.hijos.size() == 3) {
        TipoDato izq = expresion(nodo.hijos[0]);
        TipoDato der = expresion(nodo.hijos[2]);
        return operar(nodo.hijos[1].lexema, izq, der, nodo, nodo.hijos[2]);
    }
    return TipoDato::ERROR;
}

TipoDato AnalizadorSemantico::operar(const std::string& op, TipoDato izq, TipoDato der,
                                     const NodoArbol& nodoOperacion, const NodoArbol& nodoDerecho) {
    if (izq == TipoDato::ERROR || der == TipoDato::ERROR) return TipoDato::ERROR;
    const std::string donde = "en '" + textoDe(nodoOperacion) + "': ";
    const std::string recibio = tipoToString(izq) + " y " + tipoToString(der);

    if (op == "+" || op == "-" || op == "*" || op == "/") {
        if (esNumerico(izq) && esNumerico(der)) {
            if (op == "/" && esCeroLiteral(nodoDerecho)) {
                error(donde + "division entre cero", nodoDerecho);
                return TipoDato::ERROR;
            }
            return (izq == TipoDato::FLOAT || der == TipoDato::FLOAT) ? TipoDato::FLOAT : TipoDato::INT;
        }
        error(donde + "el operador '" + op + "' requiere operandos numericos (int o float), pero recibio " + recibio,
              nodoOperacion);
        return TipoDato::ERROR;
    }

    if (op == "%") {
        if (izq == TipoDato::INT && der == TipoDato::INT) {
            if (esCeroLiteral(nodoDerecho)) {
                error(donde + "modulo entre cero", nodoDerecho);
                return TipoDato::ERROR;
            }
            return TipoDato::INT;
        }
        error(donde + "el operador '%' solo funciona con int, pero recibio " + recibio, nodoOperacion);
        return TipoDato::ERROR;
    }

    if (op == "<" || op == ">" || op == "<=" || op == ">=") {
        if (esNumerico(izq) && esNumerico(der)) return TipoDato::BOOL;
        error(donde + "el operador '" + op + "' solo compara numeros, pero recibio " + recibio, nodoOperacion);
        return TipoDato::ERROR;
    }

    if (op == "==" || op == "!=") {
        if (izq == TipoDato::CADENA || der == TipoDato::CADENA) {
            error(donde + "no se pueden comparar cadenas con '" + op + "'", nodoOperacion);
            return TipoDato::ERROR;
        }
        if ((esNumerico(izq) && esNumerico(der)) || izq == der) return TipoDato::BOOL;
        error(donde + "no se puede comparar un valor " + tipoToString(izq) + " con un valor " + tipoToString(der),
              nodoOperacion);
        return TipoDato::ERROR;
    }

    if (op == "&&" || op == "||") {
        if (izq == TipoDato::BOOL && der == TipoDato::BOOL) return TipoDato::BOOL;
        error(donde + "el operador '" + op + "' requiere operandos bool, pero recibio " + recibio, nodoOperacion);
        return TipoDato::ERROR;
    }

    return TipoDato::ERROR;
}

void AnalizadorSemantico::condicion(TipoDato tipo, const std::string& estructura, const NodoArbol& nodoExpr) {
    if (tipo == TipoDato::ERROR || tipo == TipoDato::BOOL) return;
    if (tipo == TipoDato::INT) {
        advertencia("la condicion del " + estructura + " es int, no bool; se tomara como verdadera si es distinta de 0",
                    nodoExpr);
        return;
    }
    error("la condicion del " + estructura + " debe ser bool, pero '" + textoDe(nodoExpr) + "' es de tipo " +
          tipoToString(tipo), nodoExpr);
}

// Revisa si un valor de tipo 'tipoExpr' se puede guardar en la variable 's'
void AnalizadorSemantico::asignarTipo(Simbolo& s, TipoDato tipoExpr, const NodoArbol& donde) {
    if (tipoExpr == TipoDato::ERROR) return;   // el error ya se reporto
    if (s.tipo == tipoExpr) return;
    if (s.tipo == TipoDato::FLOAT && tipoExpr == TipoDato::INT) return;   // promocion int -> float
    if (s.tipo == TipoDato::INT && tipoExpr == TipoDato::FLOAT) {
        advertencia("se asigna un float a la variable int '" + s.nombre + "': se perderan los decimales", donde);
        return;
    }
    if (tipoExpr == TipoDato::CADENA) {
        error("no se puede asignar una cadena a '" + s.nombre +
              "': las cadenas solo se usan como formato de printf/scanf", donde);
        return;
    }
    error("no se puede asignar un valor de tipo " + tipoToString(tipoExpr) + " a la variable '" + s.nombre +
          "' de tipo " + tipoToString(s.tipo), donde);
}

// ======================= printf / scanf =======================

void AnalizadorSemantico::validarPrintf(const NodoArbol& nodo, const std::string& formato,
                                        const std::vector<Argumento>& args) {
    const int erroresAntes = totalErrores();
    const std::string fmt = quitarComillas(formato);
    std::vector<Especificador> esp = leerEspecificadores(fmt);

    for (auto& e : esp) {
        if (e.tipo == TipoDato::ERROR)
            error("en printf, el especificador de formato '" + e.texto + "' no es valido", nodo);
        else if (e.largo && e.conv != 'f') {
            error("en printf, '" + e.texto + "' es para long, que no existe en el subconjunto", nodo);
            e.tipo = TipoDato::ERROR;
        }
    }

    std::vector<TipoDato> tipos;
    for (const auto& a : args) {
        if (a.conAmpersand) {
            error("printf recibe valores, no direcciones: quita el '&' antes de '" + a.nodo->lexema + "'", *a.nodo);
            tipos.push_back(TipoDato::ERROR);
        } else {
            tipos.push_back(expresion(*a.nodo));
        }
    }

    if (esp.size() != args.size())
        error("printf tiene " + std::to_string(esp.size()) + " especificador(es) de formato pero recibe " +
              std::to_string(args.size()) + " argumento(s)", nodo);

    for (size_t k = 0; k < esp.size() && k < args.size(); k++) {
        if (esp[k].tipo == TipoDato::ERROR || tipos[k] == TipoDato::ERROR) continue;
        bool compatible = esp[k].tipo == tipos[k] ||
                          (esp[k].tipo == TipoDato::INT && tipos[k] == TipoDato::BOOL);   // bool se imprime 0/1
        if (!compatible)
            error("en printf, " + esp[k].texto + " (argumento " + std::to_string(k + 1) + ") espera un valor " +
                  tipoToString(esp[k].tipo) + ", pero '" + textoDe(*args[k].nodo) + "' es de tipo " +
                  tipoToString(tipos[k]), *args[k].nodo);
    }

    if (totalErrores() == erroresAntes) {
        std::vector<std::string> marcas;
        for (size_t k = 0; k < args.size(); k++) marcas.push_back(marcaDe(*args[k].nodo, tipos[k]));
        interpretar("printf -> mostraria en pantalla: \"" + construirSalida(fmt, marcas) + "\"", nodo);
    } else {
        interpretar("printf -> no se interpreta porque la llamada tiene errores semanticos", nodo);
    }
}

void AnalizadorSemantico::validarScanf(const NodoArbol& nodo, const std::string& formato,
                                       const std::vector<Argumento>& args) {
    const int erroresAntes = totalErrores();
    std::vector<Especificador> esp = leerEspecificadores(quitarComillas(formato));

    for (auto& e : esp) {
        if (e.conv == 's') {
            error("en scanf, '%s' necesita un arreglo de char, y el subconjunto no tiene cadenas", nodo);
            e.tipo = TipoDato::ERROR;
        } else if (e.tipo == TipoDato::ERROR) {
            error("en scanf, el especificador de formato '" + e.texto + "' no es valido", nodo);
        } else if (e.largo && e.conv != 'f') {
            error("en scanf, '" + e.texto + "' es para long, que no existe en el subconjunto", nodo);
            e.tipo = TipoDato::ERROR;
        }
    }

    if (esp.size() != args.size())
        error("scanf tiene " + std::to_string(esp.size()) + " especificador(es) de formato pero recibe " +
              std::to_string(args.size()) + " variable(s)", nodo);

    std::vector<std::string> destinos;
    for (size_t k = 0; k < args.size(); k++) {
        const Argumento& a = args[k];
        if (!a.conAmpersand) {
            if (esSoloIdentificador(*a.nodo))
                error("en scanf falta '&' antes de '" + a.nodo->hijos[0].lexema +
                      "' (scanf necesita la direccion de la variable)", *a.nodo);
            else
                error("scanf solo puede guardar valores en variables (&variable), pero recibio '" +
                      textoDe(*a.nodo) + "'", *a.nodo);
            continue;
        }

        const std::string& nombre = a.nodo->lexema;
        Simbolo* s = buscar(nombre);
        if (!s) {
            error("scanf intenta guardar en '" + nombre + "', que no ha sido declarada" + pistaAmbito(nombre), *a.nodo);
            continue;
        }
        s->inicializada = true;   // scanf le da un valor a la variable

        if (k < esp.size() && esp[k].tipo != TipoDato::ERROR) {
            if (s->tipo == TipoDato::BOOL)
                error("scanf no puede leer un bool: no existe un especificador de formato para ese tipo ('" +
                      nombre + "' es bool)", *a.nodo);
            else if (esp[k].tipo != s->tipo)
                error("en scanf, " + esp[k].texto + " lee un " + tipoToString(esp[k].tipo) + ", pero '" + nombre +
                      "' es de tipo " + tipoToString(s->tipo), *a.nodo);
            else if (esp[k].largo)
                error("en scanf, " + esp[k].texto + " lee un double; para la variable float '" + nombre + "' usa %f",
                      *a.nodo);
        }
        destinos.push_back("un valor " + tipoToString(s->tipo) + " y lo guardaria en '" + nombre + "'");
    }

    if (totalErrores() == erroresAntes) {
        std::string texto = "scanf -> esperaria que el usuario escriba ";
        for (size_t k = 0; k < destinos.size(); k++)
            texto += (k > 0 ? "; despues " : "") + destinos[k];
        interpretar(texto, nodo);
    } else {
        interpretar("scanf -> no se interpreta porque la llamada tiene errores semanticos", nodo);
    }
}
