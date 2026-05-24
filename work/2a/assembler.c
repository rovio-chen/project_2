/**
 * Project 1
 * Assembler code fragment for LC-2K
 */

#include <stdbool.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

//I added this
#include <ctype.h>

//Every LC2K file will contain less than 1000 lines of assembly.
#define MAXLINELENGTH 1000

int readAndParse(FILE *, char *, char *, char *, char *, char *);
static void checkForBlankLinesInCode(FILE *inFilePtr);
static void checkForInstructionsAfterFill(FILE *inFilePtr);
static inline int isNumber(char *);
static inline void printHexToFile(FILE *, int);

// My helper structs
struct lbs_st {
    char lb[MAXLINELENGTH];
    int ln_num;
    bool is_global;
};

struct sym_st {
    char lb[MAXLINELENGTH];
    char loc;
    int offset;
};

struct reloc_st {
    int offset;     
    char op[6]; 
    char lb[MAXLINELENGTH];
};

int
main(int argc, char **argv)
{
    char *inFileString, *outFileString;
    FILE *inFilePtr, *outFilePtr;
    char label[MAXLINELENGTH], opcode[MAXLINELENGTH], arg0[MAXLINELENGTH],
            arg1[MAXLINELENGTH], arg2[MAXLINELENGTH];

    if (argc != 3) {
        printf("error: usage: %s <assembly-code-file> <machine-code-file>\n",
            argv[0]);
        exit(1);
    }

    inFileString = argv[1];
    outFileString = argv[2];

    inFilePtr = fopen(inFileString, "r");
    if (inFilePtr == NULL) {
        printf("error in opening %s\n", inFileString);
        exit(1);
    }

    // Check for blank lines in the middle of the code.
    checkForBlankLinesInCode(inFilePtr);

    // Check for instructions after .fill directive.
    checkForInstructionsAfterFill(inFilePtr);

    outFilePtr = fopen(outFileString, "w");
    if (outFilePtr == NULL) {
        printf("error in opening %s\n", outFileString);
        exit(1);
    }

    int ln_ct = 0;
    int lb_ct = 0;
    int text_size = 0;
    int data_size = 0;
    struct lbs_st lbs[MAXLINELENGTH];
    while (readAndParse(inFilePtr, label, opcode, arg0, arg1, arg2)){
        if(label[0] != '\0'){
            for(int i = 0; i < lb_ct; ++i){
                if (!strcmp(lbs[i].lb, label)){
                    printf("error: duplicated label %s\n", label);
                    exit(1);
                }

            }
            if(strlen(label) > 6){
                    printf("error: label too long: %s\n", label);
                    exit(1);
                }
            if(!isalpha(label[0])){
                printf("error: begins with non-letter: %s\n", label);
                exit(1);
            }
            for (int i = 0; label[i] != '\0'; i++){
                if (!isalnum(label[i])){
                    printf("error: contain char other than alnum: %s\n", label);
                    exit(1);
                }
            }
            strcpy(lbs[lb_ct].lb, label);
            lbs[lb_ct].ln_num = ln_ct;
            lbs[lb_ct].is_global = isupper(label[0]);
            lb_ct++;
        }
        if (strcmp(opcode, ".fill") == 0) {
            data_size++;
        } else {
            text_size++;
        }
        ln_ct++;
    }

    /* this is how to rewind the file ptr so that you start reading from the
        beginning of the file */
    rewind(inFilePtr);

    int text_mc[MAXLINELENGTH];
    int data_mc[MAXLINELENGTH];
    int text_ct = 0, data_ct = 0;

    struct sym_st syms[MAXLINELENGTH];
    int sym_ct = 0;

    struct reloc_st relocs[MAXLINELENGTH];
    int reloc_ct = 0;

    // Fill symbol table with locally-defined global label
    for (int i = 0; i < lb_ct; ++i) {
        if (lbs[i].is_global) {
            strcpy(syms[sym_ct].lb, lbs[i].lb);
            if (lbs[i].ln_num < text_size) {
                syms[sym_ct].loc = 'T';
                syms[sym_ct].offset = lbs[i].ln_num;
            } else {
                syms[sym_ct].loc = 'D';
                syms[sym_ct].offset = lbs[i].ln_num - text_size;
            }
            sym_ct++;
        }
    }

    while (readAndParse(inFilePtr, label, opcode, arg0, arg1, arg2)){
        int mc = 0;
        //add instruction
        if (strcmp(opcode, "add") == 0){
            int regA, regB, destReg;
            if(isNumber(arg0)){
                regA = atoi(arg0);
            } else {
                printf("error: non-int regA %s\n", arg0);
                exit(1);
            }
            if(isNumber(arg1)){
                regB = atoi(arg1);
            } else {
                printf("error: non-int regB %s\n", arg1);
                exit(1);
            }
            if(isNumber(arg2)){
                destReg = atoi(arg2);
            } else {
                printf("error: non-int destReg %s\n", arg2);
                exit(1);
            }

            if (regA < 0 || regA > 7 || regB < 0 || regB > 7 || destReg < 0 || destReg > 7){
                printf("error: some registor out of range");
                exit(1);
            }

            mc = mc | (regA << 19);
            mc = mc | (regB << 16);
            mc = mc | destReg;

        }
        //nor instruction
        else if (strcmp(opcode, "nor") == 0){
            int regA, regB, destReg;
            if(isNumber(arg0)){
                regA = atoi(arg0);
            } else {
                printf("error: non-int regA %s\n", arg0);
                exit(1);
            }
            if(isNumber(arg1)){
                regB = atoi(arg1);
            } else {
                printf("error: non-int regB %s\n", arg1);
                exit(1);
            }
            if(isNumber(arg2)){
                destReg = atoi(arg2);
            } else {
                printf("error: non-int destReg %s\n", arg2);
                exit(1);
            }

            if (regA < 0 || regA > 7 || regB < 0 || regB > 7 || destReg < 0 || destReg > 7){
                printf("error: some registor out of range");
                exit(1);
            }

            mc = 0b001 << 22;
            mc = mc | (regA << 19);
            mc = mc | (regB << 16);
            mc = mc | destReg;
        }
        //lw instruction
        else if (strcmp(opcode, "lw") == 0){
            int regA, regB;
            int offsetField = -99999;
            if(isNumber(arg0)){
                regA = atoi(arg0);
            } else {
                printf("error: non-int regA %s\n", arg0);
                exit(1);
            }
            if(isNumber(arg1)){
                regB = atoi(arg1);
            } else {
                printf("error: non-int regB %s\n", arg1);
                exit(1);
            }
            if(isNumber(arg2)){
                offsetField = atoi(arg2);
            } else{
                if (strcmp(arg2, "Stack") != 0) {
                    for (int i = 0; i < lb_ct; ++i){
                        if (strcmp(lbs[i].lb, arg2) == 0) {
                            offsetField = lbs[i].ln_num;
                            break;
                        }
                    }
                }
                if (offsetField == -99999 && isupper(arg2[0])) {
                    offsetField = 0;
                    bool already = false;
                    for (int i = 0; i < sym_ct; ++i) {
                        if (strcmp(syms[i].lb, arg2) == 0) { already = true; break; }
                    }
                    if (!already) {
                        strcpy(syms[sym_ct].lb, arg2);
                        syms[sym_ct].loc = 'U';
                        syms[sym_ct].offset = 0;
                        sym_ct++;
                    }
                }
                relocs[reloc_ct].offset = text_ct;
                strcpy(relocs[reloc_ct].op, "lw");
                strcpy(relocs[reloc_ct].lb, arg2);
                reloc_ct++;
            }
            if (offsetField == -99999){
                printf("error: label undefined %s\n", arg2);
                exit(1);
            }
            if (regA < 0 || regA > 7 || regB < 0 || regB > 7){
                printf("error: some registor out of range");
                exit(1);
            }
            if (offsetField < -32768 || offsetField > 32767){
                printf("error: offset out of range %s\n", arg2);
                exit(1);
            }
            mc = 0b010 << 22;
            mc = mc | (regA << 19);
            mc = mc | (regB << 16);
            mc |= offsetField & 0xFFFF;
        }
        //sw instruction
        else if (strcmp(opcode, "sw") == 0){
            int regA, regB;
            int offsetField = -99999;
            if(isNumber(arg0)){
                regA = atoi(arg0);
            } else {
                printf("error: non-int regA %s\n", arg0);
                exit(1);
            }
            if(isNumber(arg1)){
                regB = atoi(arg1);
            } else {
                printf("error: non-int regB %s\n", arg1);
                exit(1);
            }
            if(isNumber(arg2)){
                offsetField = atoi(arg2);
            } else{
                if (strcmp(arg2, "Stack") != 0) {
                    for (int i = 0; i < lb_ct; ++i){
                        if (strcmp(lbs[i].lb, arg2) == 0) {
                            offsetField = lbs[i].ln_num;
                            break;
                        }
                    }
                }
                if (offsetField == -99999 && isupper(arg2[0])) {
                    offsetField = 0;
                    bool already = false;
                    for (int i = 0; i < sym_ct; ++i) {
                        if (strcmp(syms[i].lb, arg2) == 0) { already = true; break; }
                    }
                    if (!already) {
                        strcpy(syms[sym_ct].lb, arg2);
                        syms[sym_ct].loc = 'U';
                        syms[sym_ct].offset = 0;
                        sym_ct++;
                    }
                }
                relocs[reloc_ct].offset = text_ct;
                strcpy(relocs[reloc_ct].op, "sw");
                strcpy(relocs[reloc_ct].lb, arg2);
                reloc_ct++;
            }
            if (offsetField == -99999){
                printf("error: label undefined %s\n", arg2);
                exit(1);
            }
            if (regA < 0 || regA > 7 || regB < 0 || regB > 7){
                printf("error: some registor out of range");
                exit(1);
            }
            if (offsetField < -32768 || offsetField > 32767){
                printf("error: offset out of range %s\n", arg2);
                exit(1);
            }
            mc = 0b011 << 22;
            mc = mc | (regA << 19);
            mc = mc | (regB << 16);
            mc |= offsetField & 0xFFFF;
        }
        //beq instruction
        else if (strcmp(opcode, "beq") == 0){
            int regA, regB;
            int offsetField = -99999;
            if(isNumber(arg0)){
                regA = atoi(arg0);
            } else {
                printf("error: non-int regA %s\n", arg0);
                exit(1);
            }
            if(isNumber(arg1)){
                regB = atoi(arg1);
            } else {
                printf("error: non-int regB %s\n", arg1);
                exit(1);
            }
            if(isNumber(arg2)){
                offsetField = atoi(arg2);
            } else{
                for (int i = 0; i < lb_ct; ++i){
                    if (strcmp(lbs[i].lb, arg2) == 0) {
                        offsetField = lbs[i].ln_num - text_ct - 1;
                        break;
                    }
                }
            }
            if (offsetField == -99999){
                printf("error: beq references undefined label %s\n", arg2);
                exit(1);
            }
            if (regA < 0 || regA > 7 || regB < 0 || regB > 7){
                printf("error: some registor out of range");
                exit(1);
            }
            if (offsetField < -32768 || offsetField > 32767){
                printf("error: offset out of range %s\n", arg2);
                exit(1);
            }
            mc = 0b100 << 22;
            mc = mc | (regA << 19);
            mc = mc | (regB << 16);
            mc |= offsetField & 0xFFFF;
        }
        //jalr instruction
        else if (strcmp(opcode, "jalr") == 0){
            int regA, regB;
            if(isNumber(arg0)){
                regA = atoi(arg0);
            } else {
                printf("error: non-int regA %s\n", arg0);
                exit(1);
            }
            if(isNumber(arg1)){
                regB = atoi(arg1);
            } else {
                printf("error: non-int regB %s\n", arg1);
                exit(1);
            }
            if (regA < 0 || regA > 7 || regB < 0 || regB > 7){
                printf("error: some registor out of range");
                exit(1);
            }
            mc = 0b101 << 22;
            mc = mc | (regA << 19);
            mc = mc | (regB << 16);
        }
        //halt instruction
        else if (strcmp(opcode, "halt") == 0){
            mc = 0b110 << 22;
        }
        //noop instruction
        else if (strcmp(opcode, "noop") == 0){
            mc = 0b111 << 22;
        }
        //.fill
        else if (strcmp(opcode, ".fill") == 0){
            int filled = 0;
            int fill = 0;
            if(isNumber(arg0)){
                fill = atoi(arg0);
                filled = 1;
            } else{
                if (strcmp(arg0, "Stack") != 0) {
                    for (int i = 0; i < lb_ct; ++i){
                        if (strcmp(lbs[i].lb, arg0) == 0) {
                            fill = lbs[i].ln_num;
                            filled = 1;
                            break;
                        }
                    }
                }
                if (!filled && isupper(arg0[0])) {
                    fill = 0;
                    filled = 1;
                    bool already = false;
                    for (int i = 0; i < sym_ct; ++i) {
                        if (strcmp(syms[i].lb, arg0) == 0) { already = true; break; }
                    }
                    if (!already) {
                        strcpy(syms[sym_ct].lb, arg0);
                        syms[sym_ct].loc = 'U';
                        syms[sym_ct].offset = 0;
                        sym_ct++;
                    }
                }
                relocs[reloc_ct].offset = data_ct;
                strcpy(relocs[reloc_ct].op, ".fill");
                strcpy(relocs[reloc_ct].lb, arg0);
                reloc_ct++;
            }
            if(filled == 0){
                printf("error: invalid fill input %s\n", arg0);
                exit(1);
            }
            mc = fill;
        }
        //not valid opcode
        else{
            printf("error: invalid opcode %s\n", opcode);
            exit(1);
        }

        if (strcmp(opcode, ".fill") == 0) {
            data_mc[data_ct++] = mc;
        } else {
            text_mc[text_ct++] = mc;
        }
    }

    // Final Object File Print-out
    fprintf(outFilePtr, "%d %d %d %d\n", text_size, data_size, sym_ct, reloc_ct);
    for (int i = 0; i < text_ct; ++i) printHexToFile(outFilePtr, text_mc[i]);
    for (int i = 0; i < data_ct; ++i) printHexToFile(outFilePtr, data_mc[i]);
    for (int i = 0; i < sym_ct; ++i) {
        fprintf(outFilePtr, "%s %c %d\n", syms[i].lb, syms[i].loc, syms[i].offset);
    }
    for (int i = 0; i < reloc_ct; ++i) {
        fprintf(outFilePtr, "%d %s %s\n", relocs[i].offset, relocs[i].op, relocs[i].lb);
    }

    return(0);
}

// My helper functions


// Returns non-zero if the line contains only whitespace.
static int lineIsBlank(char *line) {
    char whitespace[4] = {'\t', '\n', '\r', ' '};
    int nonempty_line = 0;
    for(int line_idx=0; line_idx < strlen(line); ++line_idx) {
        int line_char_is_whitespace = 0;
        for(int whitespace_idx = 0; whitespace_idx < 4; ++ whitespace_idx) {
            if(line[line_idx] == whitespace[whitespace_idx]) {
                line_char_is_whitespace = 1;
                break;
            }
        }
        if(!line_char_is_whitespace) {
            nonempty_line = 1;
            break;
        }
    }
    return !nonempty_line;
}

// Exits 2 if file contains an empty line anywhere other than at the end of the file.
// Note calling this function rewinds inFilePtr.
static void checkForBlankLinesInCode(FILE *inFilePtr) {
    char line[MAXLINELENGTH];
    int blank_line_encountered = 0;
    int address_of_blank_line = 0;
    rewind(inFilePtr);

    for(int address = 0; fgets(line, MAXLINELENGTH, inFilePtr) != NULL; ++address) {
        // Check for line too long
        if (strlen(line) >= MAXLINELENGTH-1) {
            printf("error: line too long\n");
            exit(1);
        }

        // Check for blank line.
        if(lineIsBlank(line)) {
            if(!blank_line_encountered) {
                blank_line_encountered = 1;
                address_of_blank_line = address;
            }
        } else {
            if(blank_line_encountered) {
                printf("Invalid Assembly: Empty line at address %d\n", address_of_blank_line);
                exit(2);
            }
        }
    }
    rewind(inFilePtr);
}

// Exits 2 if file contains a non-.fill instruction after the first .fill directive.
// Note calling this function rewinds inFilePtr.
static void checkForInstructionsAfterFill(FILE *inFilePtr) {
    char label[MAXLINELENGTH], opcode[MAXLINELENGTH], arg0[MAXLINELENGTH],
         arg1[MAXLINELENGTH], arg2[MAXLINELENGTH];
    int fill_section_started = 0;
    int address_of_first_fill = 0;
    rewind(inFilePtr);

    for(int address = 0; readAndParse(inFilePtr, label, opcode, arg0, arg1, arg2); ++address) {
        // Check if we've encountered a .fill directive
        if (!strcmp(opcode, ".fill")) {
            if (!fill_section_started) {
                fill_section_started = 1;
                address_of_first_fill = address;
            }
        } else {
            // Non-.fill instruction found
            if (fill_section_started) {
                printf("Invalid Assembly: non-.fill instruction \"%s\" at address %d after .fill at address %d\n",
                       opcode, address, address_of_first_fill);
                exit(2);
            }
        }
    }
    rewind(inFilePtr);
}


/*
* NOTE: The code defined below is not to be modifed as it is implimented correctly.
*/

/*
 * Read and parse a line of the assembly-language file.  Fields are returned
 * in label, opcode, arg0, arg1, arg2 (these strings must have memory already
 * allocated to them).
 *
 * Return values:
 *     0 if reached end of file
 *     1 if all went well
 *
 * exit(1) if line is too long.
 */
int
readAndParse(FILE *inFilePtr, char *label, char *opcode, char *arg0,
    char *arg1, char *arg2)
{
    char line[MAXLINELENGTH];
    char *ptr = line;

    /* delete prior values */
    label[0] = opcode[0] = arg0[0] = arg1[0] = arg2[0] = '\0';

    /* read the line from the assembly-language file */
    if (fgets(line, MAXLINELENGTH, inFilePtr) == NULL) {
	/* reached end of file */
        return(0);
    }

    /* check for line too long */
    if (strlen(line) == MAXLINELENGTH-1) {
	printf("error: line too long\n");
	exit(1);
    }

    // Ignore blank lines at the end of the file.
    if(lineIsBlank(line)) {
        return 0;
    }

    /* is there a label? */
    ptr = line;
    if (sscanf(ptr, "%[^\t\n ]", label)) {
	/* successfully read label; advance pointer over the label */
        ptr += strlen(label);
    }

    /*
     * Parse the rest of the line.  Would be nice to have real regular
     * expressions, but scanf will suffice.
     */
    sscanf(ptr, "%*[\t\n\r ]%[^\t\n\r ]%*[\t\n\r ]%[^\t\n\r ]%*[\t\n\r ]%[^\t\n\r ]%*[\t\n\r ]%[^\t\n\r ]",
        opcode, arg0, arg1, arg2);

    return(1);
}

static inline int
isNumber(char *string)
{
    int num;
    char c;
    return((sscanf(string, "%d%c",&num, &c)) == 1);
}


// Prints a machine code word in the proper hex format to the file
static inline void
printHexToFile(FILE *outFilePtr, int word) {
    fprintf(outFilePtr, "0x%08X\n", word);
}
