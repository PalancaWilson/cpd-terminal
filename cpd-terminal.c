/**
 * cpd-terminal.c
 * Terminal Paralelo Simples - Etapa 1
 * 
 * Este programa implementa um terminal que permite executar múltiplos
 * programas em paralelo como processos filhos em background.
 * 
 * Funcionalidades da Etapa 1:
 * - Executar programas com até 5 argumentos
 * - Processos executam em background (não bloqueiam o terminal)
 * - Comando "exit" termina o programa aguardando todos os filhos
 * - Apresenta PID e código de retorno de cada processo filho
 */


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <time.h>
#include <pthread.h>
#include <errno.h>
#include "commandlinereader.h"

/* Constantes do programa */
#define MAX_ARGUMENTOS 5      /* Número máximo de argumentos por comando */
#define TAMANHO_LINHA 1024    /* Tamanho máximo da linha de comando */
#define CAMINHO_MAX 256       /* Tamanho máximo do caminho do programa */
#define TEMPO_ESPERA 1        /* Tempo de espera quando não há processos (segundos) */

/* Estrutura para armazenar informação de um processo filho */
typedef struct informacao {
    pid_t pid;                    /* Identificador do processo */
    time_t tempo_inicio;            /* Momento de criação */
    time_t tempo_fim;               /* Momento de término (0 se ainda ativo) */
    struct informacao *prox_processo; /* Ponteiro para o próximo nó */
} informacao_processo;


/* Estrutura de dados compartilhada entre a thread principal e a thread monitora */
typedef struct {
    informacao_processo *lista;         /* Lista de processos filhos */
    int num_processos;              /* Número de processos ativos */
    int flag_terminar;              /* Flag para sinalizar término da thread monitora */
    pthread_mutex_t mutex;          /* Mutex para proteção dos dados compartilhados */
} dados_compartilhados;



/* Variáveis globais */
dados_compartilhados dados;       /* Dados compartilhados entre threads */
pthread_t thread_monitora;          /* Identificador da thread monitora */


/* Declaração das funções (protótipos) */


void inicializar_dados(void);
void destruir_dados(void);
void adicionar_processo(pid_t pid, time_t tempo_inicio);
void remover_processo(pid_t pid);
void atualizar_tempo_fim(pid_t pid, time_t tempo_fim);
void *funcao_thread_monitora(void *arg);
void aguardar_processo(void);
int executar_programa(char *caminho, char *argumentos[], int num_args);
void processar_comando_exit(void);
void processar_comando_execucao(char *linha);
void imprimir_relatorio_final(void);



/**
 * Inicializa a estrutura de dados compartilhada
 */
void inicializar_dados(void) {
    dados.lista = NULL;
    dados.num_processos = 0;
    dados.flag_terminar = 0;
    
    /* Inicializa o mutex */
    if (pthread_mutex_init(&dados.mutex, NULL) != 0) {
        fprintf(stderr, "ERRO: Falha ao inicializar mutex\n");
        exit(EXIT_FAILURE);
    }
}

/**
 * Atualiza o tempo de término de um processo específico
 * 
 * @param pid        Identificador do processo
 * @param tempo_fim  Momento de término do processo
 */
void atualizar_tempo_fim(pid_t pid, time_t tempo_fim) {
    informacao_processo *atual;
    int encontrado = 0;
    
    pthread_mutex_lock(&dados.mutex);
    
    /* Procura o processo na lista */
    atual = dados.lista;
    while (atual != NULL) {
        if (atual->pid == pid) {
            atual->tempo_fim = tempo_fim;
            encontrado = 1;
            break;
        }
        atual = atual->prox_processo;
    }
    
    pthread_mutex_unlock(&dados.mutex);
    
    if (!encontrado) {
        printf("[AVISO] Processo %d nao encontrado na lista para atualizacao\n", pid);
    }
}

//Adiciona um processo à lista de processos filhos
void adicionar_processo(pid_t pid, time_t tempo_inicio){

   informacao_processo *novo;
    
    /* Aloca memória para o novo nó */
    novo = (informacao_processo*)malloc(sizeof(informacao_processo));
    if (novo == NULL) {
        fprintf(stderr, "ERRO: Falha ao alocar memoria para processo %d\n", pid);
        return;
    }
    
    /* Preenche os dados do processo */
    novo->pid = pid;
    novo->tempo_inicio = tempo_inicio;
    novo->tempo_fim = 0;  /* 0 indica que ainda não terminou */
    
    /* Protege a seção crítica com mutex */
    pthread_mutex_lock(&dados.mutex);
    
    /* Insere no início da lista (mais eficiente) */
    novo->prox_processo = dados.lista;
    dados.lista = novo;
    dados.num_processos++;
    
    printf("[SISTEMA] Processo %d adicionado. Total ativos: %d\n", 
           pid, dados.num_processos);
    
    pthread_mutex_unlock(&dados.mutex);
}

// Remove um processo da lista de processos filhos
void remover_processo (pid_t pid){

    informacao_processo *atual;
    informacao_processo *anterior;
    int encontrado = 0;
    
    pthread_mutex_lock(&dados.mutex);
    
    atual = dados.lista;
    anterior = NULL;
    
    /* Procura o processo na lista */
    while (atual != NULL) {
        if (atual->pid == pid) {
            /* Remove o nó da lista */
            if (anterior == NULL) {
                /* Remove o primeiro elemento */
                dados.lista = atual->prox_processo;
            } else {
                /* Remove elemento do meio ou fim */
                anterior->prox_processo = atual->prox_processo;
            }
            
            free(atual);
            dados.num_processos--;
            encontrado = 1;
            break;
        }
        
        anterior = atual;
        atual = atual->prox_processo;
    }
    
    pthread_mutex_unlock(&dados.mutex);
    
    if (encontrado) {
        printf("[SISTEMA] Processo %d removido. Restam ativos: %d\n", 
               pid, dados.num_processos);
    }
}

/**
 * Destroi a estrutura de dados compartilhada e libera recursos
 */
void destruir_dados(void) {
    informacao_processo *atual = dados.lista;
    informacao_processo *proximo;
    
    /* Libera toda a lista encadeada */
    while (atual != NULL) {
        proximo = atual->prox_processo;
        free(atual);
        atual = proximo;
    }
    
    /* Destroi o mutex */
    pthread_mutex_destroy(&dados.mutex);
}

/*
 * Função executada pela thread monitora
 * 
 * Esta thread é responsável por:
 * - Aguardar a terminação dos processos filhos
 * - Registrar os tempos de término
 * - Manter o contador de processos atualizado
 * 
 * @param arg Argumento (não utilizado)
 * @return NULL
 */
void *funcao_thread_monitora(void *arg) {
    int status;
    pid_t pid_terminado;
    time_t tempo_fim;
    int num_processos_atual;
    int flag_terminar_atual;
    
    /* Evita warning de parâmetro não utilizado */
    (void)arg;
    
    printf("[THREAD MONITORA] Iniciada e aguardando processos...\n");
    
    while (1) {
        /* Verifica o estado atual (com proteção) */
        pthread_mutex_lock(&dados.mutex);
        num_processos_atual = dados.num_processos;
        flag_terminar_atual = dados.flag_terminar;
        pthread_mutex_unlock(&dados.mutex);
        
        /* Condição de término: flag ativa e sem processos ativos */
        if (flag_terminar_atual && num_processos_atual == 0) {
            printf("[THREAD MONITORA] Recebeu sinal de término e não há processos. Encerrando...\n");
            break;
        }
        
        /* Se não há processos ativos, espera passivamente */
        if (num_processos_atual == 0) {
            /* Espera ativa mitigada - libera a CPU por 1 segundo */
            sleep(TEMPO_ESPERA);
            continue;
        }
        
        /* Há processos ativos - aguarda a terminação de qualquer um */
        pid_terminado = waitpid(-1, &status, 0);
        
        if (pid_terminado > 0) {
            /* Processo terminou - registra o tempo */
            tempo_fim = time(NULL);
            
            /* Atualiza o tempo de término na estrutura */
            atualizar_tempo_fim(pid_terminado, tempo_fim);
            
            /* Remove o processo da lista */
            remover_processo(pid_terminado);
            
            /* Exibe informações sobre a terminação */
            if (WIFEXITED(status)) {
                printf("\n[THREAD MONITORA] Processo %d terminou normalmente com código: %d\n",
                       pid_terminado, WEXITSTATUS(status));
            } 
            else if (WIFSIGNALED(status)) {
                printf("\n[THREAD MONITORA] Processo %d terminou por sinal: %d\n",
                       pid_terminado, WTERMSIG(status));
            }
        }
        else if (pid_terminado == -1) {
            /* Erro no waitpid */
            if (errno != ECHILD) {
                /* Ignora ECHILD (não há filhos), reporta outros erros */
                perror("ERRO na thread monitora (waitpid)");
            }
        }
    }
    
    printf("[THREAD MONITORA] Encerrada com sucesso\n");
    return NULL;
}

/*
 * Aguarda por todos os processos filhos e apresenta seus códigos de retorno
*/

void aguardar_processo(void){

        printf("\n[SISTEMA] Aguardando termino de %d processo(s)...\n", dados.num_processos);
    
    /* Sinaliza para a thread monitora que deve terminar */
    pthread_mutex_lock(&dados.mutex);
    dados.flag_terminar = 1;
    pthread_mutex_unlock(&dados.mutex);
    
    /* Aguarda a thread monitora terminar */
    pthread_join(thread_monitora, NULL);
    
    printf("[SISTEMA] Todos os processos terminaram\n");
}

/**
 * Executa um programa como processo filho em background
 * 
 * @param caminho    Caminho para o programa executável
 * @param argumentos Array de argumentos (até MAX_ARGUMENTOS)
 * @param num_args   Número de argumentos no array
 * @return           0 em sucesso, -1 em erro
 */
int executar_programa(char *caminho, char *argumentos[], int num_args) {
    pid_t pid;
    time_t tempo_inicio;
    
    /* Registra o momento do início */
    tempo_inicio = time(NULL);
    
    /* Cria um novo processo filho */
    pid = fork();
    
    if (pid < 0) {
        /* Erro no fork */
        fprintf(stderr, "Falha ao criar processo filho - %s\n", 
                strerror(errno));
        return -1;
    }
    
    if (pid == 0) {
        /* --- CÓDIGO DO PROCESSO FILHO --- */
        
        /* Prepara os argumentos para a função execvp */
        char *args_exec[MAX_ARGUMENTOS + 2];
        int i;
        
        /* Primeiro argumento é o nome do programa */
        args_exec[0] = caminho;
        
        /* Copia os argumentos fornecidos */
        for (i = 0; i < num_args; i++) {
            args_exec[i + 1] = argumentos[i];
        }
        
        /* Último argumento deve ser NULL */
        args_exec[num_args + 1] = NULL;
        
        /* Executa o programa */
        execvp(caminho, args_exec);
        
        /* Se chegar aqui, houve erro */
        fprintf(stderr, " Falha ao executar %s - %s\n", 
                caminho, strerror(errno));
        
        exit(EXIT_FAILURE);
    } 
    else {
        /* --- CÓDIGO DO PROCESSO PAI (CPD-TERMINAL) --- */
        
        /* Registra o novo processo na lista compartilhada */
        adicionar_processo(pid, tempo_inicio);
        
        printf("[PRINCIPAL] Processo %d iniciado as %ld com %d argumento(s)\n", 
               pid, tempo_inicio, num_args);
        
        return 0;
    }
}

/**
 * Processa o comando "exit" - encerra o terminal de forma ordenada
 * 
 * Esta função aguarda todos os processos filhos terminarem e depois
 * apresenta o relatório final.
 */
void processar_comando_exit() {
    printf("\n[PRINCIPAL] Comando 'exit' recebido\n");
    printf("[PRINCIPAL] Encerrando terminal...\n");
    
    /* Aguarda todos os processos filhos terminarem */
    aguardar_processo();
    
    printf("\n[PRINCIPAL] Terminal encerrado com sucesso\n");
}

/**
 * Processa um comando de execução de programa
 * 
 * @param linha Linha de comando completa
 */
void processar_comando_execucao(char *linha) {
    char caminho[CAMINHO_MAX];
    char *argumentos[MAX_ARGUMENTOS];
    char *token;
    int num_args = 0;
    int i;
    
    /* Obtém o primeiro token (caminho do programa) */
    token = strtok(linha, " ");
    if (token == NULL) {
        return;
    }
    
    /* Copia o caminho do programa */
    strcpy(caminho, token);
    
    /* Obtém os argumentos (até MAX_ARGUMENTOS) */
    while ((token = strtok(NULL, " ")) != NULL && num_args < MAX_ARGUMENTOS) {
        argumentos[num_args] = token;
        num_args++;
    }
    
    /* Exibe informações sobre o comando */
    printf("\n[COMANDO] Executando: %s", caminho);
    for (i = 0; i < num_args; i++) {
        printf(" %s", argumentos[i]);
    }
    printf("\n");
    
    /* Tenta executar o programa */
    if (executar_programa(caminho, argumentos, num_args) != 0) {
        fprintf(stderr, "Falha ao executar %s\n", caminho);
        /* Continua executando mesmo com erro */
    }
}



/**
 * Imprime o relatório final com todos os processos e seus tempos de execução
 */
void imprimir_relatorio_final(void) {
    informacao_processo *atual;
    double tempo_execucao;
    
    printf("\n");
    printf("╔══════════════════════════════════════════════════════════════╗\n");
    printf("║              RELATORIO FINAL DE PROCESSOS                    ║\n");
    printf("╠══════════════════════════════════════════════════════════════╣\n");
    printf("║ PID      │ Tempo Inicio │ Tempo Fim    │ Duracao (segundos) ║\n");
    printf("╠══════════════════════════════════════════════════════════════╣\n");
    
    pthread_mutex_lock(&dados.mutex);
    
    atual = dados.lista;
    while (atual != NULL) {
        if (atual->tempo_fim > 0) {
            tempo_execucao = difftime(atual->tempo_fim, atual->tempo_inicio);
            printf("║ %-7d │ %-12ld │ %-12ld │ %-18.2f ║\n",
                   atual->pid, 
                   atual->tempo_inicio,
                   atual->tempo_fim,
                   tempo_execucao);
        } else {
            printf("║ %-7d │ %-12ld │ (nao terminou) │ %-18s ║\n",
                   atual->pid,
                   atual->tempo_inicio,
                   "N/A");
        }
        atual = atual->prox_processo;
    }
    
    pthread_mutex_unlock(&dados.mutex);
    
    printf("╚══════════════════════════════════════════════════════════════╝\n");
}
/**
 * Função principal do programa
 */
int main(int argc, char *argv[]) {
        char linha[TAMANHO_LINHA];
    char linha_processada[TAMANHO_LINHA];
    
    /* Evita warnings de parâmetros não utilizados */
    (void)argc;
    (void)argv;
    
    /* Inicializa a estrutura de dados compartilhada */
    inicializar_dados();
    
    /* Cria a thread monitora */
    if (pthread_create(&thread_monitora, NULL, funcao_thread_monitora, NULL) != 0) {
        fprintf(stderr, "Falha ao criar thread monitora\n");
        destruir_dados();
        exit(EXIT_FAILURE);
    }
    
    /* Apresenta cabeçalho do programa */
    printf("╔══════════════════════════════════════════════════════════════╗\n");
    printf("║           CPD-TERMINAL - Terminal Paralelo                   ║\n");
    printf("║                    Etapa 2: Com Monitoracao                  ║\n");
    printf("╠══════════════════════════════════════════════════════════════╣\n");
    printf("║ Comandos disponiveis:                                        ║\n");
    printf("║   <programa> [arg1 ... arg5] - Executa programa em background║\n");
    printf("║   exit                        - Termina o terminal            ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n");
    
    /* Loop principal - processa comandos até receber "exit" */
    while (1) {
        /* Exibe o prompt */
        printf("\ncpd> ");
        fflush(stdout);
        
        /* Lê uma linha de comando */
        if (CommandLineReader(linha, TAMANHO_LINHA) == NULL) {
            /* EOF (Ctrl+D) encontrado - trata como comando exit */
            printf("\n");
            processar_comando_exit();
            break;
        }
        
        /* Copia a linha para processamento */
        strcpy(linha_processada, linha);
        
        /* Ignora linhas vazias */
        if (strlen(linha_processada) == 0) {
            continue;
        }
        
        /* Verifica se é o comando "exit" */
        if (strcmp(linha_processada, "exit") == 0) {
            processar_comando_exit();
            break;
        } 
        else {
            /* É um comando de execução de programa */
            processar_comando_execucao(linha_processada);
        }
    }
    
    /* Libera recursos */
    destruir_dados();
    
    return 0;
}