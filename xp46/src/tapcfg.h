static int withTap(char*data,int n,int cap){
 const char*in="\"inbounds\":[";
 const char*tap="{\"type\":\"tun\",\"interface_name\":\"Dimobox\",\"address\":[\"10.245.0.2/30\"],\"mtu\":1500,\"auto_route\":false,\"stack\":\"gvisor\"},";
 char*pos=strstr(data,in);int len=strlen(tap);
 if(!pos||n<=0||n+len>=cap)return 0;
 pos+=strlen(in);memmove(pos+len,pos,strlen(pos)+1);memcpy(pos,tap,len);
 return n+len;
}
