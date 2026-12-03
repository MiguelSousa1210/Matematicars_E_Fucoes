# Compilar com MinGW (Windows/MSYS2) ou Linux:  make
CC = gcc
CFLAGS = -O2 -Wall
LIBS = $(shell pkg-config --cflags --libs allegro-5 allegro_image-5 allegro_font-5 allegro_ttf-5 allegro_primitives-5 allegro_audio-5 allegro_acodec-5) -lm

jogo: main.c
	$(CC) $(CFLAGS) main.c -o jogo $(LIBS)
