/* Legacy BIOS has no GOP framebuffer; keep serial-only builds independent. */
void gop_put(char c){(void)c;}
void gop_mouse(int x,int y,unsigned buttons){(void)x;(void)y;(void)buttons;}
int gop_key(char c){(void)c;return 0;}
unsigned gop_input_epoch(void){return 0;}
void gop_dashboard(int ok,int model,int network){(void)ok;(void)model;(void)network;}
int gop_chat_cancelled(void){return 0;}

void gop_status_poll(void){}
