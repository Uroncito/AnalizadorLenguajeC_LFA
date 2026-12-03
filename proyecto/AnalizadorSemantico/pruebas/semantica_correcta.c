// Programa semanticamente correcto: usa todos los tipos y estructuras
int edad;
float promedio = 0.0;
float suma = 0;
char inicial = 'A';
bool mayor;
int i;

printf("Escribe tu edad: ");
scanf("%d", &edad);
mayor = edad >= 18 && edad < 120;

if (!mayor) {
    printf("Eres menor de edad\n");
} else if (edad > 60) {
    printf("Eres adulto mayor\n");
} else {
    printf("Tienes %d anios\n", edad);
}

for (i = 0; i < 3; i++) {
    suma += i * 2.5;
}
promedio = suma / 3;

while (promedio > 1.0) {
    promedio -= 0.5;
}

printf("Promedio: %f, inicial: %c\n", promedio, inicial);
printf("Residuo: %d\n", edad % 7);
