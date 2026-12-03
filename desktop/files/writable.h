/* Local workspace view, included after GOP drawing helpers are declared. */
static Workspace ws;
static int file_write;
static unsigned ws_selected,ws_trash,ws_mode,ws_field,ws_cursor,ws_pending,ws_discard;
static char ws_name[WS_NAME],ws_text[WS_TEXT];
static const char *ws_message;
static void ws_wipe(void *p,unsigned n){volatile unsigned char *b=p;while(n--)*b++=0;}
static unsigned ws_len(const char *s){unsigned n=0;while(s[n])n++;return n;}
static void ws_draft_clear(void){
 ws_wipe(ws_name,sizeof ws_name);ws_wipe(ws_text,sizeof ws_text);
 ws_mode=ws_field=ws_cursor=ws_pending=ws_discard=0;
}
static void ws_close(void){ws_draft_clear();ws_wipe(&ws,sizeof ws);file_write=0;ws_selected=WS_FILES;ws_trash=0;ws_message=0;}
static void ws_select(void){
 unsigned state=ws_trash?2:1;
 if(ws_selected<WS_FILES&&ws.files[ws_selected].state==state)return;
 ws_selected=WS_FILES;for(unsigned i=0;i<WS_FILES;i++)if(ws.files[i].state==state){ws_selected=i;break;}
}
static void ws_start(void){
 BlockDevice d;ws_close();file_write=1;ws_message="Không tìm thấy ổ ACWORK1 ghi được";
 if(ata_workspace_open(&d)&&ws_mount(&ws,d)){ws_message="Ổ riêng - lưu cục bộ";ws_select();}
}
static void ws_draft(unsigned mode,unsigned i){
 ws_draft_clear();ws_mode=mode;ws_selected=i;
 if(ws.files[i].state==1){if(mode!=3)ui_add(ws_name,ws.files[i].name);if(mode==1)ui_add(ws_text,ws.files[i].text);}
 ws_cursor=ws_len(ws_name);ws_message="Chưa lưu - Ctrl+S để lưu";
}
static void ws_save_draft(void){
 int ok=ws_mode==1?ws_save(&ws,ws_selected,ws_name,ws_text,ws_len(ws_text)):
 ws_mode==2?ws_rename(&ws,ws_selected,ws_name):ws_copy(&ws,ws_selected,ws_name);
 if(ok){ws_draft_clear();ws_message="Đã lưu trên ổ dữ liệu";ws_select();}
 else ws_message=ws.ready?"Tên trùng, không hợp lệ hoặc hết chỗ":"Lỗi ghi - giữ bản nháp; mở lại ổ";
}
static void ws_key(char c){
 if(ws_mode){
  if(c==19){ws_save_draft();return;}
  if(c==27){if(ws_discard){ws_draft_clear();ws_select();ws_message="Đã bỏ bản nháp";}else{ws_discard=1;ws_message="Nhấn Esc lần nữa để bỏ bản nháp";}return;}
  if(c==9&&ws_mode==1){ws_field^=1;ws_cursor=ws_len(ws_field?ws_text:ws_name);ws_discard=0;return;}
  char*s=ws_field?ws_text:ws_name;unsigned n=ws_len(s),cap=ws_field?WS_TEXT:WS_NAME;
  if(c==3){if(ws_cursor){do{ws_cursor--;}while(ws_cursor&&((unsigned char)s[ws_cursor]&0xc0)==0x80);}return;}
  if(c==4){if(ws_cursor<n){do{ws_cursor++;}while(ws_cursor<n&&((unsigned char)s[ws_cursor]&0xc0)==0x80);}return;}
  if(c==8){if(!ws_cursor)return;unsigned end=ws_cursor;
   do{ws_cursor--;}while(ws_cursor&&((unsigned char)s[ws_cursor]&0xc0)==0x80);
   for(unsigned i=ws_cursor,j=end;j<=n;i++,j++)s[i]=s[j];}
  else if(((unsigned char)c>=32&&(unsigned char)c<=126)||(ws_field&&c==10)){
   if(n+1>=cap){ws_message="Đã đạt giới hạn";return;}
   for(unsigned i=n+1;i>ws_cursor;i--)s[i]=s[i-1];s[ws_cursor++]=c;
  }else return;
  ws_discard=0;ws_message="Chưa lưu - Ctrl+S để lưu";return;
 }
 if(ws_pending){
  if(c==10){int ok=ws_move(&ws,ws_selected,ws_pending==3?0:ws_pending);ws_pending=0;ws_select();ws_message=ok?"Đã cập nhật trên ổ":"Lỗi ghi - mở lại ổ";}
  else if(c==27){ws_pending=0;ws_message="Đã hủy";}
  return;
 }
 if(c==27||c=='u'){ws_close();return;}
 if(!ws.ready){if(c=='r')ws_start();return;}
 if(c=='t'){ws_trash^=1;ws_selected=WS_FILES;ws_select();return;}
 if(c==1||c==2){
  if(ws_selected>=WS_FILES)return;
  for(int i=(int)ws_selected+(c==1?-1:1);i>=0&&i<(int)WS_FILES;i+=c==1?-1:1)if(ws.files[i].state==(ws_trash?2u:1u)){ws_selected=(unsigned)i;break;}
  return;
 }
 if(!ws_trash&&c=='n'){int i=ws_free(&ws);if(i<0)ws_message="Hết chỗ - dọn thùng rác";else ws_draft(1,(unsigned)i);return;}
 if(ws_selected>=WS_FILES)return;
 if(c==10){if(ws_trash){ws_pending=1;ws_message="Enter: khôi phục | Esc: hủy";}else ws_draft(1,ws_selected);}
 else if(!ws_trash&&c=='r')ws_draft(2,ws_selected);
 else if(!ws_trash&&c=='c'){if(ws_free(&ws)<0)ws_message="Hết chỗ";else ws_draft(3,ws_selected);}
 else if(c=='d'){ws_pending=ws_trash?3:2;ws_message=ws_trash?"Enter: xóa khỏi thùng rác | Esc: hủy":"Enter: đưa vào thùng rác | Esc: hủy";}
}
static unsigned ws_skip(unsigned ht){
 unsigned rows=ht>336?(ht-336)/36:1,rank=0;
 if(!rows)rows=1;
 for(unsigned i=0;i<ws_selected&&i<WS_FILES;i++)if(ws.files[i].state==(ws_trash?2u:1u))rank++;
 return rank>=rows?rank-rows+1:0;
}
static void ws_button(const UefiBoot*h,unsigned x,unsigned y,unsigned w,const char*s){panel(h,x,y,w,30,ADE_BORDER,ADE_ELEVATED);title_clipped(h,x+7,y+4,w-14,s);}
static void ws_draw(const UefiBoot*h,unsigned left,unsigned area,unsigned ht){
 unsigned x=left+32,w=area-64,bw=(w-18)/4;char info[96],*p;
 title(h,left+18,78,"Tài liệu cá nhân");title_clipped(h,left+18,108,area-36,"AICore Workspace - ổ thử nghiệm cục bộ");
 panel(h,left+18,140,area-36,ht-146,ADE_BORDER,ADE_PANEL);
 if(ws_mode){
  title(h,x,150,ws_mode==1?"Chỉnh sửa":ws_mode==2?"Đổi tên":"Tạo bản sao");
  panel(h,x,180,w,34,ws_field?ADE_BORDER:ADE_PRIMARY,ADE_ELEVATED);
  char name[WS_NAME+2];unsigned n=ws_len(ws_name),k=0;
  for(unsigned i=0;i<=n;i++){if(!ws_field&&i==ws_cursor)name[k++]='|';name[k++]=ws_name[i];}
  title_clipped(h,x+10,186,w-20,name);
  if(ws_mode==1){
   panel(h,x,226,w,ht-370,ws_field?ADE_PRIMARY:ADE_BORDER,ADE_ELEVATED);
   char view[401];n=ws_len(ws_text);unsigned pos=ws_field?ws_cursor:n,start=pos>120?pos-120:0,end=start+398<n?start+398:n;k=0;
   while(start<pos&&((unsigned char)ws_text[start]&0xc0)==0x80)start++;
   while(end>start&&((unsigned char)ws_text[end]&0xc0)==0x80)end--;
   for(unsigned i=start;i<=end;i++){if(ws_field&&i==pos)view[k++]='|';if(i<end)view[k++]=ws_text[i];}
   view[k]=0;wrapped(h,x+10,236,w-20,ht-150,view);
   p=ui_add(info,"Byte: ");p=ui_num(p,n);ui_add(p," / 1975");title_clipped(h,x,ht-143,w,info);
  }
  ws_button(h,x,ht-126,bw,"Lưu");ws_button(h,x+bw+6,ht-126,bw,"Bỏ");
  title_clipped(h,x,ht-66,w,"Tab: tên/nội dung | Ctrl+S: lưu | Esc: bỏ");
 }else{
  title(h,x,150,ws_trash?"Thùng rác":"Tài liệu đã lưu");
  unsigned used=0;for(unsigned i=0;i<WS_FILES;i++)if(ws.files[i].state)used++;
  p=ui_add(info,"Đã dùng: ");p=ui_num(p,used);ui_add(p," / 8 mục");title_clipped(h,x,178,w,info);
  unsigned row=210,skip=ws_skip(ht);
  if(ws.ready)for(unsigned i=0;i<WS_FILES&&row+32<ht-126;i++)if(ws.files[i].state==(ws_trash?2u:1u)){
   if(skip){skip--;continue;}panel(h,x,row,w,32,i==ws_selected?ADE_PRIMARY:ADE_BORDER,ADE_ELEVATED);
   title_clipped(h,x+10,row+5,w-110,ws.files[i].name);p=ui_num(info,ws.files[i].len);ui_add(p," B");title_clipped(h,x+w-90,row+5,80,info);row+=36;
  }
  if(row==210)title_clipped(h,x,214,w,ws.ready?"Chưa có tài liệu":"Ổ không khả dụng - R để mở lại");
  if(ws_pending){ws_button(h,x,ht-126,bw,"Xác nhận");ws_button(h,x+bw+6,ht-126,bw,"Hủy");}
  else{
   ws_button(h,x,ht-126,bw,ws_trash?"Khôi phục":"Tạo mới");
   ws_button(h,x+bw+6,ht-126,bw,ws_trash?"Xóa hẳn":"Đổi tên");
   ws_button(h,x+2*(bw+6),ht-126,bw,ws_trash?"Tài liệu":"Sao chép");
   ws_button(h,x+3*(bw+6),ht-126,bw,ws_trash?"Quay lại":"Xóa");
  }
  title_clipped(h,x,ht-66,w,ws_trash?"Enter: khôi phục | D: xóa | T: tài liệu":"N: tạo | R: tên | C: sao | D: xóa | T: rác");
 }
 title_clipped(h,x,ht-90,w,ws_message?ws_message:"");
}
static void ws_pointer(unsigned left,unsigned area,unsigned ht,int mx,int my){
 unsigned x=left+32,w=area-64,bw=(w-18)/4;
 if(mx<(int)x||mx>=(int)(x+w))return;
 if(my>=(int)ht-126&&my<(int)ht-96){
  unsigned off=(unsigned)mx-x,slot=off/(bw+6);if(slot>=4||off%(bw+6)>=bw)return;
  if(ws_mode){if(slot==0)ws_key(19);else if(slot==1)ws_key(27);}
  else if(ws_pending){if(slot<2)ws_key(slot==0?10:27);}
  else if(ws_trash){const char keys[]={10,'d','t','t'};ws_key(keys[slot]);}
  else {const char keys[]={'n','r','c','d'};ws_key(keys[slot]);}
  return;
 }
 if(ws_mode){if(my>=180&&my<214){ws_field=0;ws_cursor=ws_len(ws_name);}else if(ws_mode==1&&my>=226&&my<(int)ht-150){ws_field=1;ws_cursor=ws_len(ws_text);}return;}
 if(ws_pending||!ws.ready||my<210||my>=(int)ht-126)return;
 unsigned rank=(unsigned)(my-210)/36+ws_skip(ht);
 for(unsigned i=0;i<WS_FILES;i++)if(ws.files[i].state==(ws_trash?2u:1u)){if(!rank){if(ws_selected==i)ws_key(10);else ws_selected=i;return;}rank--;}
}
