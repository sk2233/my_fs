cfs:
	gcc -std=gnu99 c/main.c -o cfs -D_FILE_OFFSET_BITS=64 -lfuse
gofs:
	go build -o gofs