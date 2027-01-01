#include "cJSON.h"
static const char* vmstr(cJSON*root,const char*name,const char*def){
 cJSON*x=cJSON_GetObjectItemCaseSensitive(root,name);
 return !x?def:cJSON_IsString(x)?x->valuestring:"\x01";
}
static void jsonTitle513(cJSON*obj,Profile*p){
 const char*keys[]={"remarks","name","ps","remark","title","tag",NULL};
 for(int i=0;keys[i];i++){
  cJSON*x=cJSON_GetObjectItemCaseSensitive(obj,keys[i]);
  if(cJSON_IsString(x)&&title513(p,x->valuestring))return;
 }
}
static int vmparse(char*s,Profile*p){
 char data[8200],plain[8200];size_t n=0;
 s[strcspn(s,"#")]=0;size_t l=strlen(s);if(!l||l>8192)return 0;
 for(size_t j=0;j<l;j++)data[j]=s[j]=='-'?'+':s[j]=='_'?'/':s[j];
 while(l%4)data[l++]='=';
 if(mbedtls_base64_decode((unsigned char*)plain,sizeof plain-1,&n,(unsigned char*)data,l)||!n||memchr(plain,0,n))return 0;
 plain[n]=0;if(strstr(plain,"\\u0000"))return 0;
 cJSON*root=cJSON_ParseWithOpts(plain,NULL,1);int ok=0;
 if(!cJSON_IsObject(root))goto done;
 for(cJSON*x=root->child;x;x=x->next){
  if(cJSON_GetObjectItemCaseSensitive(root,x->string)!=x)goto done;
  if((EQ(x->string,"allowInsecure")||EQ(x->string,"insecure")||EQ(x->string,"skip-cert-verify"))&&
    !cJSON_IsFalse(x)&&!(cJSON_IsNumber(x)&&x->valuedouble==0)&&!(cJSON_IsString(x)&&(EQ(x->valuestring,"false")||EQ(x->valuestring,"0"))))goto done;
 }
 const char*host=vmstr(root,"add",""),*id=vmstr(root,"id",""),*net=vmstr(root,"net","tcp");
 const char*sni=vmstr(root,"sni",""),*path=vmstr(root,"path",""),*wsHost=vmstr(root,"host","");
 const char*sec=vmstr(root,"scy","auto"),*header=vmstr(root,"type","none");
 if(!validhost(host)||strlen(id)!=36||!EQ(vmstr(root,"tls",""),"tls")||(*header&&!EQ(header,"none")))goto done;
 if(*sec&&!EQ(sec,"auto")&&!EQ(sec,"aes-128-gcm")&&!EQ(sec,"chacha20-poly1305"))goto done;
 cJSON*aid=cJSON_GetObjectItemCaseSensitive(root,"aid");
 if(aid&&!((cJSON_IsNumber(aid)&&aid->valuedouble==0)||(cJSON_IsString(aid)&&EQ(aid->valuestring,"0"))))goto done;
 for(int k=0;k<36;k++)if((k==8||k==13||k==18||k==23)?id[k]!='-':hex(id[k])<0)goto done;
 cJSON*port=cJSON_GetObjectItemCaseSensitive(root,"port");
 if(cJSON_IsNumber(port)){if(port->valueint!=port->valuedouble)goto done;p->port=port->valueint;}
 else if(cJSON_IsString(port)&&strlen(port->valuestring)<=5&&strspn(port->valuestring,"0123456789")==strlen(port->valuestring))p->port=atoi(port->valuestring);
 if(p->port<1||p->port>65535)goto done;
 if(!*sni)sni=*wsHost?wsHost:host;
 if(!validhost(sni))goto done;
 if(EQ(net,"ws")){
  p->ws=1;if(*path&&(*path!='/'||strlen(path)>1024||strpbrk(path," \r\n\t")))goto done;
  if(*wsHost&&!validhost(wsHost))goto done;
  strcpy(p->path,*path?path:"/");strcpy(p->wsHost,wsHost);
 }else if(!EQ(net,"tcp")||(*path&&strcmp(path,"/")))goto done;
 strcpy(p->host,host);strcpy(p->sni,sni);strcpy(p->uuid,id);strcpy(p->cipher,*sec?sec:"auto");p->proto=VM;if(!*p->title)jsonTitle513(root,p);ok=1;
done:
 cJSON_Delete(root);SecureZeroMemory(plain,sizeof plain);SecureZeroMemory(data,sizeof data);return ok;
}
