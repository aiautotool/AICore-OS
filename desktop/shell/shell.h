#ifndef AICORE_DESKTOP_SHELL_H
#define AICORE_DESKTOP_SHELL_H
#define ADE_APP_COUNT 12u
#define ADE_QUERY_CAP 32u
typedef struct {const char *name,*keywords;unsigned icon,page,window;} AdeApp;
typedef struct {int x,y,w,h;} AdeShellRect;
typedef struct {AdeShellRect apps,system,search,overlay;int columns;} AdeShellLayout;
typedef struct {char query[ADE_QUERY_CAP];unsigned length,selected;} AdeSearch;
extern const AdeApp ade_apps[ADE_APP_COUNT];
int ade_shell_contains(AdeShellRect r,int x,int y);
AdeShellLayout ade_shell_layout(int width,int height);
AdeShellRect ade_shell_card(AdeShellLayout layout,unsigned index);
void ade_search_reset(AdeSearch *s);
unsigned ade_search_results(const AdeSearch *s,unsigned out[ADE_APP_COUNT]);
int ade_search_edit(AdeSearch *s,int key);
void ade_search_move(AdeSearch *s,int direction);
#endif
