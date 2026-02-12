#include <stdio.h>
#include "file_reader.h"
#include "tested_declarations.h"
#include "rdebug.h"
#include "tested_declarations.h"
#include "rdebug.h"

int main() {
/*    disk_t * disk = disk_open_from_file("first_fat16_volume.img");
    if(!disk){
        printf("nie przeczytal dysku \n");
    }
    volume_t * volume = fat_open(disk,0);
    if(!volume){
        printf("nie przeczytal woluminu %d\n",errno);
    }
    file_t * file = file_open(volume,"jan");
    if(!file) {
        printf("nie przeczytal pliku%d\n",errno);
    }
    printf("Hello, World!\n");*/

    char napis[] = "janek1txt";


    int i = strncmp("janek", napis, strchr(napis,'.') - napis);
    printf("jan %ld %d", napis - strchr(napis,'.') - (long)napis,i);


    return 0;
}




