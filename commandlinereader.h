/**
 * commandlinereader.h
 * Biblioteca para leitura de linhas de comando com tratamento de backslash
 * 
 * Esta biblioteca fornece uma função para ler linhas de comando de forma robusta,
 * tratando caracteres de escape e permitindo espaços em argumentos.
 */

#ifndef COMMANDLINEREADER_H
#define COMMANDLINEREADER_H

/**
 * Lê uma linha de comando do stdin
 * 
 * @param linha   Buffer onde será armazenada a linha lida
 * @param tamanho Tamanho máximo do buffer
 * @return        Ponteiro para a linha lida ou NULL em caso de erro/EOF
 */
char* CommandLineReader(char* linha, int tamanho);

#endif /* COMMANDLINEREADER_H */
