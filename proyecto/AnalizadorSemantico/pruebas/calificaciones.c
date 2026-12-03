// Programa correcto: calcula el promedio de 3 calificaciones
int n = 3;
int contador;
float calificacion;
float suma = 0.0;
float promedio;
char grupo = 'B';
bool aprobado;
bool excelente;

printf("Grupo %c: captura de calificaciones\n", grupo);

for (contador = 1; contador <= n; contador++) {
    printf("Calificacion %d: ", contador);
    scanf("%f", &calificacion);
    suma += calificacion;
}

promedio = suma / n;
aprobado = promedio >= 6.0;
excelente = promedio >= 9.0 && promedio <= 10.0;

if (excelente) {
    printf("Promedio %f: excelente\n", promedio);
} else if (aprobado) {
    printf("Promedio %f: aprobado\n", promedio);
} else {
    float faltante = 6.0 - promedio;
    printf("Promedio %f: reprobado, faltan %f puntos\n", promedio, faltante);
}

int intentos = 0;
while (!aprobado && intentos < 2) {
    intentos++;
    printf("Intento extra %d de 2\n", intentos);
}

if (n % 2 == 1 || intentos > 0) {
    printf("Fin del programa\n");
}