use mhgu_link::{Client,Hello,Reply,Event};
use mhgu_link_ffi::*;
use std::time::{Duration,Instant};
use std::ffi::CString;
use std::net::TcpStream;
fn join(port:u16, slot:u8, mac:u8, account:u8)->Client {
    let mut h=Hello::default(); h.mac=[2,0,0,0,0,mac];h.account=[account;8];
    let mut c=Client::from_stream(TcpStream::connect(("127.0.0.1",port)).unwrap(),&h).unwrap();
    c.stream_clone().unwrap().set_read_timeout(Some(Duration::from_secs(4))).unwrap();
    assert!(matches!(c.reply().unwrap(),Reply::Welcome{..}));
    c.send_aux(&[0xEB,1,slot]).unwrap();c
}
#[test]
fn kick_targets_authenticated_slot_and_bans_account_not_other_peer() {
    let mut info=vec![0u8;0x480]; info[0x4b]=2;info[0x66]=4;info[0x67]=1;info[0x73]=1;
    let name=CString::new("host").unwrap();let mut port=0;
    assert!(mhgu_ldn_host(0,&mut port,name.as_ptr(),info.as_ptr(),info.len() as u32));
    let mut a=join(port,1,1,1);let mut b=join(port,2,2,2);
    std::thread::sleep(Duration::from_millis(150));
    assert!(!mhgu_ldn_autokick(3)); // two known peers; no guessed target
    assert!(mhgu_ldn_autokick(1));
    let deadline=Instant::now()+Duration::from_secs(4);let mut notice=false;let mut gone=false;
    while Instant::now()<deadline {
        match a.recv() { Ok(Event::Aux(d)) if d==[0xEB,2,5] => notice=true, Ok(Event::Destroy(_))=>{gone=true;break},Err(_)=>break,_=>{} }
    }
    assert!(notice && gone);
    // Same account with a changed MAC remains banned; another peer keeps its link.
    let mut h=Hello::default();h.mac=[2,0,0,0,0,99];h.account=[1;8];
    let mut retry=Client::from_stream(TcpStream::connect(("127.0.0.1",port)).unwrap(),&h).unwrap();
    assert!(matches!(retry.reply().unwrap(),Reply::Refuse(_)));
    mhgu_ldn_send_aux([0xCC,0x42].as_ptr(),2);
    let mut heard=false;
    for _ in 0..8 { if let Ok(Event::Aux(d))=b.recv() { if d==[0xCC,0x42] {heard=true;break;} } }
    assert!(heard);mhgu_ldn_leave();
}

