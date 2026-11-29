#define main pages_main
#include "pages_test.c"
#undef main
static void dump(const char *tag){ uint32_t c,i; printf("%-28s", tag); for(c=0;c<4;c++){ if(hidden_col(c)){printf(" [hid]");continue;} card_read(c); printf(" ["); for(i=0;i<ct_n;i++) printf("%s%s", i?"|":"", ct_s[i]); printf("]"); } printf("\n"); }
int main(void){
 fresh(0); goto_page("TWIN MOD"); set_twin(TT_LP,1); frames(64); dump("TWIN MOD LP");
 set_twin(TT_COMB,1); frames(64); dump("TWIN MOD COMB");
 goto_page("TWIN CHAIN"); set_twin(TT_LP,1); XV(TSEL,X_ROUTE)=0; TSEL->p[P_DRV2]=0; TSEL->p[P_BLEND]=0; frames(64); dump("TWIN CHAIN");
 goto_page("TWIN FILTER"); set_twin(TT_LP,1); frames(64); dump("TWIN FILTER LP");
 goto_page("SUB OSC"); frames(64); dump("SUB OSC");
 goto_page("CYCLE ENV 1/2"); frames(64); dump("CYCLE 1/2");
 goto_page("CYCLE ENV 2/2"); frames(64); dump("CYCLE 2/2");
 goto_page("MULTI FILTER 1/2"); frames(64); dump("MULTI FILTER 1/2");
 goto_page("MULTI FILTER 2/2"); frames(64); dump("MULTI FILTER 2/2");
 printf("TT_COMB=%d\n", TT_COMB);
 return 0; }
