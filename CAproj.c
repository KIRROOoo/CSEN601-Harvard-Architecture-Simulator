#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <ctype.h>

#define INST_MEM_SIZE 1024
#define DATA_MEM_SIZE 2048
#define NUM_REGS 64

uint16_t inst_mem[INST_MEM_SIZE];
uint8_t data_mem[DATA_MEM_SIZE];
int8_t R[NUM_REGS];
uint16_t PC = 0;
uint8_t SREG = 0;
uint16_t program_length = 0;

#define FLAG_C 0b00010000
#define FLAG_V 0b00001000
#define FLAG_N 0b00000100
#define FLAG_S 0b00000010
#define FLAG_Z 0b00000001

typedef struct {
    uint16_t instruction;
    uint16_t pc;
    bool valid;
} IF_ID_Reg;

typedef struct {
    uint16_t instruction;
    uint16_t pc;
    uint8_t opcode;
    uint8_t r1_idx;
    uint8_t r2_idx;
    int8_t imm;
    int8_t val1;
    int8_t val2;
    bool valid;
} ID_EX_Reg;

IF_ID_Reg if_id = {0, 0, false};
ID_EX_Reg id_ex = {0, 0, 0, 0, 0, 0, 0, 0, false};

int clock_cycles = 1;
bool program_finished = false;
bool flush_pipeline = false;
uint16_t branch_target = 0;

#define OP_ADD  0
#define OP_SUB  1
#define OP_MUL  2
#define OP_MOVI 3
#define OP_BEQZ 4
#define OP_ANDI 5
#define OP_EOR  6
#define OP_BR   7
#define OP_SLC  8
#define OP_SRC  9
#define OP_LDR  10
#define OP_STR  11

void set_flag(uint8_t flag, bool value) {
    if (value) SREG |= flag;
    else SREG &= ~flag;
}

bool get_flag(uint8_t flag) {
    return (SREG & flag) != 0;
}

bool starts_with(const char *str, const char *prefix) {
    return strncmp(str, prefix, strlen(prefix)) == 0;
}

void parse_program(const char* filename) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        printf("Error opening file %s\n", filename);
        exit(1);
    }

    char line[256];
    uint16_t addr = 0;
    while (fgets(line, sizeof(line), file)) {
        if (addr >= INST_MEM_SIZE) break;

        char *ptr = line;
        while (*ptr == ' ' || *ptr == '\t') ptr++;
        if (*ptr == '\n' || *ptr == '\r' || *ptr == '\0' || *ptr == '#') continue;

        char opcode_str[10];
        int r1, r2, imm;
        uint16_t inst = 0;
        
        for(int i = 0; line[i]; i++) {
            if(line[i] == ',') line[i] = ' ';
        }

        if (sscanf(ptr, "%s", opcode_str) == 1) {
            if (strcmp(opcode_str, "ADD") == 0) {
                sscanf(ptr, "%*s R%d R%d", &r1, &r2);
                inst = (OP_ADD << 12) | ((r1 & 0x3F) << 6) | (r2 & 0x3F);
            } else if (strcmp(opcode_str, "SUB") == 0) {
                sscanf(ptr, "%*s R%d R%d", &r1, &r2);
                inst = (OP_SUB << 12) | ((r1 & 0x3F) << 6) | (r2 & 0x3F);
            } else if (strcmp(opcode_str, "MUL") == 0) {
                sscanf(ptr, "%*s R%d R%d", &r1, &r2);
                inst = (OP_MUL << 12) | ((r1 & 0x3F) << 6) | (r2 & 0x3F);
            } else if (strcmp(opcode_str, "MOVI") == 0) {
                sscanf(ptr, "%*s R%d %d", &r1, &imm);
                inst = (OP_MOVI << 12) | ((r1 & 0x3F) << 6) | (imm & 0x3F);
            } else if (strcmp(opcode_str, "BEQZ") == 0) {
                sscanf(ptr, "%*s R%d %d", &r1, &imm);
                inst = (OP_BEQZ << 12) | ((r1 & 0x3F) << 6) | (imm & 0x3F);
            } else if (strcmp(opcode_str, "ANDI") == 0) {
                sscanf(ptr, "%*s R%d %d", &r1, &imm);
                inst = (OP_ANDI << 12) | ((r1 & 0x3F) << 6) | (imm & 0x3F);
            } else if (strcmp(opcode_str, "EOR") == 0) {
                sscanf(ptr, "%*s R%d R%d", &r1, &r2);
                inst = (OP_EOR << 12) | ((r1 & 0x3F) << 6) | (r2 & 0x3F);
            } else if (strcmp(opcode_str, "BR") == 0) {
                sscanf(ptr, "%*s R%d R%d", &r1, &r2);
                inst = (OP_BR << 12) | ((r1 & 0x3F) << 6) | (r2 & 0x3F);
            } else if (strcmp(opcode_str, "SLC") == 0) {
                sscanf(ptr, "%*s R%d %d", &r1, &imm);
                inst = (OP_SLC << 12) | ((r1 & 0x3F) << 6) | (imm & 0x3F);
            } else if (strcmp(opcode_str, "SRC") == 0) {
                sscanf(ptr, "%*s R%d %d", &r1, &imm);
                inst = (OP_SRC << 12) | ((r1 & 0x3F) << 6) | (imm & 0x3F);
            } else if (strcmp(opcode_str, "LDR") == 0) {
                sscanf(ptr, "%*s R%d %d", &r1, &imm);
                inst = (OP_LDR << 12) | ((r1 & 0x3F) << 6) | (imm & 0x3F);
            } else if (strcmp(opcode_str, "STR") == 0) {
                sscanf(ptr, "%*s R%d %d", &r1, &imm);
                inst = (OP_STR << 12) | ((r1 & 0x3F) << 6) | (imm & 0x3F);
            } else {
                continue;
            }
            inst_mem[addr++] = inst;
        }
    }
    program_length = addr;
    fclose(file);
}

void print_binary(uint16_t inst) {
    for(int i=15; i>=0; i--) {
        printf("%d", (inst >> i) & 1);
        if(i == 12 || i == 6) printf(" ");
    }
}

void print_inst_name(uint8_t opcode) {
    const char* names[] = {"ADD", "SUB", "MUL", "MOVI", "BEQZ", "ANDI", "EOR", "BR", "SLC", "SRC", "LDR", "STR"};
    if(opcode <= 11) printf("%s", names[opcode]);
    else printf("UNKNOWN");
}

void execute_stage() {
    if (!id_ex.valid) return;

    uint8_t opcode = id_ex.opcode;
    uint8_t r1 = id_ex.r1_idx;
    uint8_t r2 = id_ex.r2_idx;
    int8_t imm = id_ex.imm;

    printf("Execute: ");
    print_inst_name(opcode);
    printf(" (PC: %d)\n", id_ex.pc);
    printf("  Input: R1=R%d(%d)", r1, id_ex.val1);
    
    if (opcode == OP_ADD || opcode == OP_SUB || opcode == OP_MUL || opcode == OP_EOR || opcode == OP_BR) {
        printf(", R2=R%d(%d)\n", r2, id_ex.val2);
    } else {
        printf(", IMM=%d\n", imm);
    }

    int result = 0;
    bool write_r1 = false;

    switch(opcode) {
        case OP_ADD: {
            uint16_t u_r1 = (uint8_t)id_ex.val1;
            uint16_t u_r2 = (uint8_t)id_ex.val2;
            uint16_t sum = u_r1 + u_r2;
            
            result = (int8_t)u_r1 + (int8_t)u_r2;
            
            set_flag(FLAG_C, (sum & 0x100) != 0);
            
            bool r1_sign = (id_ex.val1 & 0x80) != 0;
            bool r2_sign = (id_ex.val2 & 0x80) != 0;
            bool res_sign = (result & 0x80) != 0;
            set_flag(FLAG_V, (r1_sign == r2_sign) && (r1_sign != res_sign));
            
            set_flag(FLAG_N, res_sign);
            set_flag(FLAG_S, get_flag(FLAG_N) ^ get_flag(FLAG_V));
            set_flag(FLAG_Z, (int8_t)result == 0);
            
            write_r1 = true;
            break;
        }
        case OP_SUB: {
            result = id_ex.val1 - id_ex.val2;
            
            bool r1_sign = (id_ex.val1 & 0x80) != 0;
            bool r2_sign = (id_ex.val2 & 0x80) != 0;
            bool res_sign = (result & 0x80) != 0;
            set_flag(FLAG_V, (r1_sign != r2_sign) && (res_sign == r2_sign));
            
            set_flag(FLAG_N, res_sign);
            set_flag(FLAG_S, get_flag(FLAG_N) ^ get_flag(FLAG_V));
            set_flag(FLAG_Z, (int8_t)result == 0);
            
            write_r1 = true;
            break;
        }
        case OP_MUL: {
            result = id_ex.val1 * id_ex.val2;
            bool res_sign = (result & 0x80) != 0;
            set_flag(FLAG_N, res_sign);
            set_flag(FLAG_Z, (int8_t)result == 0);
            write_r1 = true;
            break;
        }
        case OP_MOVI: {
            result = imm;
            write_r1 = true;
            break;
        }
        case OP_BEQZ: {
            if (id_ex.val1 == 0) {
                flush_pipeline = true;
                branch_target = id_ex.pc + 1 + imm;
                printf("  Branch Taken! New PC: %d\n", branch_target);
            } else {
                printf("  Branch Not Taken.\n");
            }
            break;
        }
        case OP_ANDI: {
            result = id_ex.val1 & imm;
            bool res_sign = (result & 0x80) != 0;
            set_flag(FLAG_N, res_sign);
            set_flag(FLAG_Z, (int8_t)result == 0);
            write_r1 = true;
            break;
        }
        case OP_EOR: {
            result = id_ex.val1 ^ id_ex.val2;
            bool res_sign = (result & 0x80) != 0;
            set_flag(FLAG_N, res_sign);
            set_flag(FLAG_Z, (int8_t)result == 0);
            write_r1 = true;
            break;
        }
        case OP_BR: {
            flush_pipeline = true;
            branch_target = ((uint8_t)id_ex.val1 << 8) | (uint8_t)id_ex.val2;
            printf("  Jump Taken! New PC: %d\n", branch_target);
            break;
        }
        case OP_SLC: {
            uint8_t u_r1 = id_ex.val1;
            uint8_t shift = imm & 0x07;
            if (shift == 0) {
                result = id_ex.val1;
            } else {
                uint8_t res = (u_r1 << shift) | (u_r1 >> (8 - shift));
                result = (int8_t)res;
            }
            
            bool res_sign = (result & 0x80) != 0;
            set_flag(FLAG_N, res_sign);
            set_flag(FLAG_Z, (int8_t)result == 0);
            write_r1 = true;
            break;
        }
        case OP_SRC: {
            uint8_t u_r1 = id_ex.val1;
            uint8_t shift = imm & 0x07;
            if (shift == 0) {
                result = id_ex.val1;
            } else {
                uint8_t res = (u_r1 >> shift) | (u_r1 << (8 - shift));
                result = (int8_t)res;
            }
            
            bool res_sign = (result & 0x80) != 0;
            set_flag(FLAG_N, res_sign);
            set_flag(FLAG_Z, (int8_t)result == 0);
            write_r1 = true;
            break;
        }
        case OP_LDR: {
            uint16_t addr = id_ex.instruction & 0x3F;
            result = data_mem[addr];
            write_r1 = true;
            printf("  Memory Read from Address %d: %d\n", addr, (int8_t)result);
            break;
        }
        case OP_STR: {
            uint16_t addr = id_ex.instruction & 0x3F;
            data_mem[addr] = id_ex.val1;
            printf("  Memory Write to Address %d: %d\n", addr, id_ex.val1);
            break;
        }
    }

    if (write_r1) {
        R[r1] = (int8_t)result;
        printf("  Output: R%d updated to %d\n", r1, R[r1]);
    }
}

void decode_stage() {
    id_ex.valid = if_id.valid;
    if (!if_id.valid) return;

    uint16_t inst = if_id.instruction;
    id_ex.instruction = inst;
    id_ex.pc = if_id.pc;
    id_ex.opcode = (inst >> 12) & 0x0F;
    id_ex.r1_idx = (inst >> 6) & 0x3F;
    
    id_ex.r2_idx = inst & 0x3F;
    id_ex.imm = (int8_t)((inst & 0x3F) << 2) >> 2;

    id_ex.valid = true;

    printf("Decode: Inst=0x%04X (PC: %d) -> Opcode=%d, R1=R%d", inst, id_ex.pc, id_ex.opcode, id_ex.r1_idx);
    printf(", R2=R%d, IMM=%d\n", id_ex.r2_idx, id_ex.imm);
    id_ex.val1 = R[id_ex.r1_idx];
    id_ex.val2 = R[id_ex.r2_idx];
}

void fetch_stage() {
    if (PC >= program_length) {
        if_id.valid = false;
        return;
    }

    uint16_t inst = inst_mem[PC];
    if_id.instruction = inst;
    if_id.pc = PC;
    if_id.valid = true;

    printf("Fetch: Inst=0x%04X from PC: %d\n", inst, PC);
    PC++;
}

void print_registers() {
    printf("\n--- Full Register Values ---\n");
    printf("PC: %d\n", PC);
    printf("SREG: 0b");
    for(int i=7; i>=0; i--) printf("%d", (SREG >> i) & 1);
    printf(" (C:%d V:%d N:%d S:%d Z:%d)\n", 
            get_flag(FLAG_C), get_flag(FLAG_V), get_flag(FLAG_N), get_flag(FLAG_S), get_flag(FLAG_Z));
    
    for (int i = 0; i < NUM_REGS; i++) {
        printf("R%d: %d\n", i, R[i]);
    }
    printf("-----------------------------\n");
}

void print_memory() {
    printf("\n--- Full Memory Values ---\n");
    printf("Instruction Memory:\n");
    
    for(int i=0; i<INST_MEM_SIZE; i++) {
        uint16_t inst = inst_mem[i];
        printf("  [%d]: 0x%04X\n", i, inst);
    }
    
    printf("Data Memory:\n");
    for(int i=0; i<DATA_MEM_SIZE; i++) {
        int8_t val = (int8_t)data_mem[i];
        printf("  [%d]: %d\n", i, val);
    }
    printf("--------------------------------\n");
}

int main(int argc, char** argv) {
    if (argc < 2) {
        printf("Usage: %s <assembly_file.txt>\n", argv[0]);
        return 1;
    }

    memset(R, 0, sizeof(R));
    memset(inst_mem, 0, sizeof(inst_mem));
    memset(data_mem, 0, sizeof(data_mem));

    parse_program(argv[1]);

    while (!program_finished) {
        printf("\n=== Clock Cycle %d ===\n", clock_cycles);
        
        flush_pipeline = false;

        execute_stage();
        decode_stage();
        fetch_stage();

        if (flush_pipeline) {
            PC = branch_target;
            if_id.valid = false;
            id_ex.valid = false;
        }

        if (!if_id.valid && !id_ex.valid && PC >= program_length) {
            program_finished = true;
        }

        clock_cycles++;
    }
    print_registers();
    print_memory();
    return 0;
}