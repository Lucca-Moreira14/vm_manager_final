#include <stdio.h>
#include <stdlib.h>

#include "memory.h"
#include "config.h"
#include "page_table.h"
#include "tlb.h"

static signed char physical_memory[NUM_FRAMES][FRAME_SIZE];

/*
 * Indica qual página está carregada em cada quadro.
 * Valor -1 indica quadro livre.
 */
static int frame_to_page[NUM_FRAMES];

static FILE *backing = NULL;

void memory_init(FILE *backing_store)
{
    backing = backing_store;

    for (int i = 0; i < NUM_FRAMES; i++) {
        frame_to_page[i] = -1;

        for (int j = 0; j < FRAME_SIZE; j++) {
            physical_memory[i][j] = 0;
        }
    }
}

static int find_free_frame(void)
{
    for (int i = 0; i < NUM_FRAMES; i++) {
        if (frame_to_page[i] == -1) {
            return i;
        }
    }

    return -1;
}

int handle_page_fault(int page)
{
    int frame = find_free_frame();

    if (frame == -1) {
        /* Sem frame livre: selecionar vítima pelo Aging Algorithm. */
        int victim_page = select_victim_page();

        /* Obter o frame que a vítima ocupa. */
        frame = page_table_get_frame(victim_page);

        /* Invalidar a vítima na tabela de páginas e no TLB. */
        page_table_invalidate(victim_page);
        tlb_remove(victim_page);
    }

    /* Carregar a página do BACKING_STORE para o frame escolhido. */
    if (backing == NULL) {
        fprintf(stderr, "Erro interno: BACKING_STORE nao inicializado.\n");
        exit(1);
    }

    if (fseek(backing, (long)page * PAGE_SIZE, SEEK_SET) != 0) {
        fprintf(stderr, "Erro: fseek falhou para pagina %d.\n", page);
        exit(1);
    }

    if (fread(physical_memory[frame], sizeof(signed char), PAGE_SIZE, backing) != PAGE_SIZE) {
        fprintf(stderr, "Erro: fread falhou para pagina %d.\n", page);
        exit(1);
    }

    /* Registrar qual página ocupa o frame e atualizar a tabela de páginas. */
    frame_to_page[frame] = page;
    page_table_update(page, frame);

    return frame;
}

int select_victim_page(void)
{
    /*
     * Seleciona a página válida com menor aging_counter (LRU aproximado).
     * Em caso de empate, escolhe a de menor índice.
     */
    int victim = -1;
    unsigned char min_aging = 0xFF;

    for (int i = 0; i < PAGE_TABLE_SIZE; i++) {
        if (!page_table_is_valid(i)) {
            continue;
        }

        unsigned char aging = page_table_get_aging_counter(i);

        if (victim == -1 || aging < min_aging) {
            min_aging = aging;
            victim    = i;
        }
    }

    return victim;
}

signed char read_memory(int frame, int offset)
{
    return physical_memory[frame][offset];
}

int get_page_loaded_in_frame(int frame)
{
    if (frame < 0 || frame >= NUM_FRAMES) {
        return -1;
    }

    return frame_to_page[frame];
}
