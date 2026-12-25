package main
import (
 "context"
 "crypto/x509"
 "io"
 "log"
 "os"
 "github.com/y0sy4/telegram-proxy/internal/config"
 "github.com/y0sy4/telegram-proxy/internal/proxy"
 "github.com/y0sy4/telegram-proxy/internal/websocket"
)
func main(){
 if len(os.Args)!=2 || (os.Args[1]!="--local" && os.Args[1]!="--local-alt") {os.Exit(1)}
 b,err:=os.ReadFile("cacert.pem");roots:=x509.NewCertPool()
 if err!=nil || !roots.AppendCertsFromPEM(b) {os.Exit(2)}
 websocket.WindowsRoots=roots
 c:=config.DefaultConfig();c.Host="127.0.0.1";c.Port=1443;if os.Args[1]=="--local-alt"{c.Port=1444};c.PoolSize=1
 s,e:=proxy.NewServer(c,log.New(io.Discard,"",0),"")
 if e!=nil {os.Exit(3)}
 if s.Start(context.Background())!=nil{os.Exit(4)}
}

