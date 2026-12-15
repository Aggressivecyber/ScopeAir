/* No long wait on the launcher or menu thread. The owner of the lock runs
 * the bridge once. Only display/SCPI readiness can cause startup retries.
 * Once a transfer starts, no command or session is ever retried here. */
static int launch_auto(void){
  if(sys3(39,PTR(SA_DIR),0700,0))return 15; /* mkdir, same mutex as menu */
  int rc=15;
  int f=sys3(5,PTR(SA_RUN),SA_NOFOLLOW|0100|0200|1,0600); /* O_CREAT|O_EXCL */
  if(f>=0){
    sys3(6,f,0,0);
    if(startup_ok()&&exists(SA_RUN)){
      int pid=sys3(2,0,0,0);
      if(!pid){
        const char *args[]={"scopeair","--auto-source",SA_SLOT,0};
        const char *env[]={"PATH=/usr/bin:/bin",0};
        sys3(11,PTR("/usr/bin/scopeair"),PTR(args),PTR(env));
        sys3(1,127,0,0);__builtin_unreachable();
      }
      if(pid>0){
        word result=0;int r;
        do{r=child_status((word)pid,&result);}while(r==-4);
        if(r==pid&&!(result&255))rc=(int)(result>>8);
      }
    }
    sys3(10,PTR(SA_RUN),0,0); /* unlink */
  }
  sys3(40,PTR(SA_DIR),0,0); /* rmdir */
  return rc;
}
static int watch_auto(void){
  const word nap[2]={1,0};
  int delay=5,tries=0,absent=0,settled=0;
  while(auto_allowed()){
    int n=sys3(162,PTR(nap),0,0);
    if(n==-4)continue;
    if(n)return 1;
    if(!startup_ok())continue;
    if(!exists("/mnt/udisk/SCOPEID.BIN")){
      if(absent<2)absent++;
      if(absent==2){tries=settled=delay=0;}
      continue;
    }
    absent=0;
    if(tries>=5||exists(SA_DIR))continue;
    if(delay){--delay;continue;}
    int d=paired_port();
    if(d<0){settled=0;continue;}
    sys3(6,d,0,0);
    if(!settled){settled=1;continue;}
    int rc=launch_auto();
    if(rc==2||rc==3||rc==4||rc==12){
      ++tries;delay=1<<tries;
    }else tries=5;
  }
  return 0;
}
