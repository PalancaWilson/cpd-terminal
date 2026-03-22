# Makefile para o projeto CPD-Terminal - Etapa 2 com Threads

# Compilador e flags
CC = gcc
CFLAGS = -Wall -Wextra -g -pthread
LDFLAGS = -lm -pthread

# Nomes dos executáveis
TERMINAL = cpd-terminal
EXEMPLO = fibonacci

# Ficheiros objeto
OBJ_TERMINAL = cpd-terminal.o commandlinereader.o
OBJ_EXEMPLO = fibonacci.o

# Alvo padrão: compila tudo
all: $(TERMINAL) $(EXEMPLO)

# Compila o terminal (com suporte a threads)
$(TERMINAL): $(OBJ_TERMINAL)
	$(CC) $(CFLAGS) -o $(TERMINAL) $(OBJ_TERMINAL) $(LDFLAGS)
	@echo "✓ Terminal compilado com sucesso (com threads): $(TERMINAL)"

# Compila o programa de exemplo Fibonacci
$(EXEMPLO): $(OBJ_EXEMPLO)
	$(CC) $(CFLAGS) -o $(EXEMPLO) $(OBJ_EXEMPLO) $(LDFLAGS)
	@echo "✓ Programa Fibonacci compilado com sucesso: $(EXEMPLO)"

# Compila o objeto principal do terminal
cpd-terminal.o: cpd-terminal.c commandlinereader.h
	$(CC) $(CFLAGS) -c cpd-terminal.c

# Compila o objeto da biblioteca de leitura de comandos
commandlinereader.o: commandlinereader.c commandlinereader.h
	$(CC) $(CFLAGS) -c commandlinereader.c

# Compila o objeto do programa Fibonacci
fibonacci.o: fibonacci.c
	$(CC) $(CFLAGS) -c fibonacci.c

# Limpa todos os ficheiros gerados
clean:
	rm -f $(TERMINAL) $(EXEMPLO) *.o
	@echo "✓ Ficheiros temporários removidos"

# Limpa e recompila tudo
rebuild: clean all

# Executa o terminal com entrada interativa
run: $(TERMINAL)
	./$(TERMINAL)

# Cria ficheiro de teste e executa
test: $(TERMINAL) $(EXEMPLO)
	@echo "=== Criando ficheiro de teste ==="
	@echo "# Arquivo de teste para o CPD-Terminal" > comandos.txt
	@echo "./fibonacci 5000" >> comandos.txt
	@echo "./fibonacci 6000" >> comandos.txt
	@echo "./fibonacci 7000" >> comandos.txt
	@echo "exit" >> comandos.txt
	@echo "=== Executando testes ==="
	./$(TERMINAL) < comandos.txt
	@echo "=== Teste concluído ==="

# Ajuda sobre os comandos disponíveis
help:
	@echo "Comandos disponíveis no Makefile:"
	@echo "  make       - Compila todos os programas"
	@echo "  make clean - Remove ficheiros temporários"
	@echo "  make run   - Executa o terminal interativamente"
	@echo "  make test  - Executa o terminal com ficheiro de teste"
	@echo "  make help  - Mostra esta mensagem de ajuda"

.PHONY: all clean rebuild run test help