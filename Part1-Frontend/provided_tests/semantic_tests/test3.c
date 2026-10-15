extern int read();
extern void print(int);

int func(int i){
	int a;
	
	if (i < 0) return 0;
	
	if (i == 0) return 1;
	a = func(i-1);
	a = a * 2;
	return a;
}
