#include<stdio.h>

#define PI 3.14

int main() {
	
	const double pi =3.14;
	
	int age ;
	
	age = 35;

	float a = 2.5;
	
	float b = 5.5;
	
	float c = 7.5;
	
	printf("Enter age: \n");
	scanf("%d", &age);
	
	printf("I am %d year old\n", age);



	printf("%10.2f", a);
	
	printf("%10.2f", b);
	
	printf("%8.2f\n", c);
	
	printf("%f\n", PI);
	
	printf("%f\n", pi);
	
	return 0;
}


