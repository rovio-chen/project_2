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
static inline int isNumber(char *);
static inline void printHexToFile(FILE *, int);
static int endsWith(char *, char *);

// My helper structs
struct lbs_st {
    char lb[MAXLINELENGTH];
    int ln_num;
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

    if (!endsWith(inFileString, ".as") &&
        !endsWith(inFileString, ".s") &&
        !endsWith(inFileString, ".lc2k")
    ) {
        printf("warning: assembly code file does not end with .as, .s, or .lc2k\n");
    }

    if (!endsWith(outFileString, ".mc")) {
        printf("error: machine code file must end with .mc\n");
        exit(1);
    }

    inFilePtr = fopen(inFileString, "r");
    if (inFilePtr == NULL) {
        printf("error in opening %s\n", inFileString);
        exit(1);
    }

    // Check for blank lines in the middle of the code.
    checkForBlankLinesInCode(inFilePtr);

    outFilePtr = fopen(outFileString, "w");
    if (outFilePtr == NULL) {
        printf("error in opening %s\n", outFileString);
        exit(1);
    }

    int ln_ct = 0;
    int lb_ct = 0;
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
            lbs[lb_ct++].ln_num = ln_ct;
        }
        ln_ct++;
    }

    /* this is how to rewind the file ptr so that you start reading from the
        beginning of the file */
    rewind(inFilePtr);

    int mc_ln_ct = 0;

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
                for (int i = 0; i < lb_ct; ++i){
                    if (strcmp(lbs[i].lb, arg2) == 0) {
                        offsetField = lbs[i].ln_num;
                        break;
                    }
                }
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
                for (int i = 0; i < lb_ct; ++i){
                    if (strcmp(lbs[i].lb, arg2) == 0) {
                        offsetField = lbs[i].ln_num;
                        break;
                    }
                }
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
                        offsetField = lbs[i].ln_num - mc_ln_ct - 1;
                        break;
                    }
                }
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
                for (int i = 0; i < lb_ct; ++i){
                    if (strcmp(lbs[i].lb, arg0) == 0) {
                        fill = lbs[i].ln_num;
                        filled = 1;
                        break;
                    }
                }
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

        mc_ln_ct++;
        printHexToFile(outFilePtr, mc);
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

// Returns 1 if string ends with substr, 0 otherwise
static int
endsWith(char *string, char *substr) {
    size_t stringLen = strlen(string);
    size_t substrLen = strlen(substr);
    if (stringLen < substrLen) {
        return 0; // string too short
    }
    char *stringEnd = string + stringLen - substrLen;
    if (strcmp(stringEnd, substr) == 0) {
        return 1;
    }
    return 0;
}
