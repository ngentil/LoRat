#include "json.h"
#include <stdio.h>
#include <string.h>
int main(){
  const char *s="{\"cmd\":\"config\",\"config\":{\"name\":\"Gate \\\"A\\\"\",\"inputs\":[{\"ch\":1,\"pin\":4,\"active_low\":true},{\"ch\":2,\"pin\":5}],\"x\":null},\"n\":-12,\"b\":false}";
  jtok_t t[64]; jdoc_t d; int n=json_parse(&d,s,strlen(s),t,64); printf("tok %d\n",n);
  int c=json_get(&d,0,"config"); char nm[32]; json_str(&d,json_get(&d,c,"name"),nm,32); printf("name %s\n",nm);
  int in=json_get(&d,c,"inputs"); printf("inputs %d\n",d.t[in].size);
  for(int i=0;i<d.t[in].size;i++){int e=json_at(&d,in,i); printf(" ch %ld pin %ld low %d\n",json_int(&d,json_get(&d,e,"ch"),-1),json_int(&d,json_get(&d,e,"pin"),-1),json_bool(&d,json_get(&d,e,"active_low"),0));}
  printf("n %ld b %d x %d cmd %d\n",json_int(&d,json_get(&d,0,"n"),0),json_bool(&d,json_get(&d,0,"b"),1),json_get(&d,c,"x"),json_eq(&d,json_get(&d,0,"cmd"),"config"));
  char buf[200]; jw_t w; jw_init(&w,buf,200); jw_obj(&w); jw_bool(&w,"ok",1); jw_int(&w,"v",-5); jw_arr(&w,"a"); jw_int(&w,0,1); jw_obj(&w); jw_str(&w,"s","q\"x"); jw_end_obj(&w); jw_end_arr(&w); jw_end_obj(&w); printf("%s\n",buf);
}
