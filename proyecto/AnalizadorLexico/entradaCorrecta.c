int edad;

printf("Ingresa tu edad: ");
scanf("%d", &edad);

if (edad < 0) {
    printf("La edad no puede ser negativa.\n");
} else if (edad < 18) {
    printf("Eres menor de edad.\n");
} else if (edad >= 60) {
    printf("Eres adulto mayor.\n");
} else {
    printf("Eres mayor de edad.\n");
}
