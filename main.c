#include <locale.h>

#include "ui.h"

/*==================== SECTION E: MAIN ====================*/


int main(void) {
    setlocale(LC_ALL, "");
    run_application();
    return 0;
}