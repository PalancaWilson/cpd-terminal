/**
 * commandlinereader.c
 * Implementação da biblioteca de leitura de comandos
 * 
 * Esta implementação trata caracteres de escape (\) permitindo que
 * espaços e outros caracteres especiais sejam incluídos nos argumentos.
 */

#include <stdio.h>
#include <string.h>
#include "commandlinereader.h"

#define MAX_LINHA 1024

char* CommandLineReader(char* linha, int tamanho) {
    int i = 0;
    int caractere;
    int escape = 0;
    
    // Lê caracteres até encontrar newline ou fim do buffer
    while (i < tamanho - 1) {
        caractere = getchar();
        
        // Verifica se chegou ao fim do ficheiro
        if (caractere == EOF) {
            if (i == 0) {
                return NULL;  // Nada foi lido
            }
            break;
        }
        
        // Trata caracteres de escape (backslash)
        if (escape) {
            // Caractere escapado: adiciona literalmente
            linha[i++] = caractere;
            escape = 0;
        } 
        else if (caractere == '\\') {
            // Encontrou backslash: próximo caractere será escapado
            escape = 1;
        }
        else if (caractere == '\n') {
            // Fim da linha
            break;
        }
        else {
            // Caractere normal
            linha[i++] = caractere;
        }
    }
    
    // Adiciona terminador nulo
    linha[i] = '\0';
    
    return linha;
}