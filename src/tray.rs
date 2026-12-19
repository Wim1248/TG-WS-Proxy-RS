#![windows_subsystem = "windows"]
use std::sync::{Mutex,atomic::{AtomicI32,Ordering::SeqCst}};
use tg_ws_proxy_rs::{config::Config,server};
unsafe extern "C" {fn gui(); fn notify_status();}
static STATE:AtomicI32=AtomicI32::new(0);
static RUN:Mutex<Option<(tokio::sync::oneshot::Sender<()>,std::thread::JoinHandle<()>)>>=Mutex::new(None);
#[unsafe(no_mangle)]
extern "C" fn halt(){
 if let Some((tx,h))=RUN.lock().unwrap().take(){let _=tx.send(());let _=h.join();}
 STATE.store(0,SeqCst);
}
#[unsafe(no_mangle)]
extern "C" fn status()->i32{STATE.load(SeqCst)}
#[unsafe(no_mangle)]
unsafe extern "C" fn launch(port:u16,key:*const u16){
 halt();
 let secret=String::from_utf16_lossy(unsafe{std::slice::from_raw_parts(key,32)});
 let (tx,rx)=tokio::sync::oneshot::channel();
 STATE.store(1,SeqCst);
 let h=std::thread::spawn(move || {
 let result=std::panic::catch_unwind(std::panic::AssertUnwindSafe(||{
 let cfg=Config::try_from_cli_line(&format!("--host 127.0.0.1 --port {port} --secret {secret} --pool-size 1")).unwrap();
 let rt=tokio::runtime::Builder::new_current_thread().enable_all().build().unwrap();
 rt.block_on(async{
 server::run_with_listen(cfg,async{let _=rx.await;}, |_| {STATE.store(2,SeqCst); unsafe{notify_status();}}).await
 })
 }));
 if !matches!(result,Ok(Ok(()))){STATE.store(-1,SeqCst); unsafe{notify_status();}}
 });
 *RUN.lock().unwrap()=Some((tx,h));
}
#[unsafe(no_mangle)]
extern "C" fn initial_port()->i32 {
 (1443..1454).find(|p| std::net::TcpListener::bind(("127.0.0.1",*p)).is_ok()).unwrap_or(1444) as i32
}
fn main(){
 let _=rustls::crypto::ring::default_provider().install_default();
 unsafe{gui();}
 halt();
}




