/* Win2000. One private event per waiter avoids lost notifications. */
typedef struct {volatile LONG busy;} pthread_mutex_t;
typedef struct DGWait {HANDLE event;struct DGWait *next;} DGWait;
typedef struct {pthread_mutex_t guard;DGWait *queue;} pthread_cond_t;
typedef volatile LONG pthread_once_t;
#define PTHREAD_ONCE_INIT 0
#define PTHREAD_MUTEX_INITIALIZER {0}
#define PTHREAD_COND_INITIALIZER {{0},NULL}
static inline int pthread_mutex_init(pthread_mutex_t *m,void*attr){m->busy=0;return 0;}
static inline int pthread_mutex_destroy(pthread_mutex_t *m){return 0;}
static inline int pthread_mutex_lock(pthread_mutex_t *m){while(InterlockedExchange(&m->busy,1)) Sleep(1);return 0;}
static inline int pthread_mutex_unlock(pthread_mutex_t *m){InterlockedExchange(&m->busy,0);return 0;}
static inline int pthread_once(pthread_once_t *v,void(*fn)(void)){
 if(InterlockedCompareExchange(v,1,0)==0){fn();InterlockedExchange(v,2);}
 else while(InterlockedCompareExchange(v,2,2)!=2) Sleep(1);
 return 0;
}
static inline int pthread_cond_init(pthread_cond_t*c,const void*attr){memset(c,0,sizeof(*c));return 0;}
static inline int pthread_cond_destroy(pthread_cond_t*c){return 0;}
static inline int dg_wake(pthread_cond_t*c,int all){
 pthread_mutex_lock(&c->guard);
 while(c->queue){DGWait*q=c->queue;c->queue=q->next;SetEvent(q->event);if(!all)break;}
 pthread_mutex_unlock(&c->guard);return 0;
}
static inline int pthread_cond_broadcast(pthread_cond_t*c){return dg_wake(c,1);}
static inline int pthread_cond_signal(pthread_cond_t*c){return dg_wake(c,0);}
static inline int dg_wait(pthread_cond_t*c,pthread_mutex_t*m,DWORD delay){
 DGWait w;w.event=CreateEventW(NULL,FALSE,FALSE,NULL);if(!w.event)return ENOMEM;
 pthread_mutex_lock(&c->guard);w.next=c->queue;c->queue=&w;pthread_mutex_unlock(&c->guard);
 pthread_mutex_unlock(m);DWORD rc=WaitForSingleObject(w.event,delay);
 pthread_mutex_lock(&c->guard);DGWait **q=&c->queue;while(*q&&*q!=&w)q=&(*q)->next;
 if(*q)*q=w.next;else rc=WAIT_OBJECT_0;
 pthread_mutex_unlock(&c->guard);CloseHandle(w.event);pthread_mutex_lock(m);
 return rc==WAIT_OBJECT_0?0:rc==WAIT_TIMEOUT?ETIMEDOUT:EINVAL;
}
static inline int pthread_cond_wait(pthread_cond_t*c,pthread_mutex_t*m){return dg_wait(c,m,INFINITE);}
static inline int pthread_cond_timedwait(pthread_cond_t*c,pthread_mutex_t*m,const struct timespec*t){
 return dg_wait(c,m,av_clip64(t->tv_sec*1000LL+t->tv_nsec/1000000-av_gettime()/1000,0,INT_MAX));
}
