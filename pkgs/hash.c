unsigned long SymbolHashFunction(char *name) {
	unsigned long result = 0;
	char c;
	while(*name) {
		c = *name++;
		if(c >= 'a' && c <= 'z')
			result = result + c - ('a'-'A');
		else
			result = result + c;
	}
	return result * 2654435769;
};


main(int argc, char *argv[]) {
	printf("hash: 0x%x\n",SymbolHashFunction(argv[1]));
}
