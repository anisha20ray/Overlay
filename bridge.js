const find=q=>Array.from(document.querySelectorAll(q)).find(b=>b.getClientRects().length && getComputedStyle(b).visibility!=='hidden');
const state=window.__overlayState??={busy:false,status:'Ready',listening:false};
const ready=b=>b&&!b.disabled&&b.getAttribute('aria-disabled')!=='true';
const content=e=>(e?.value??e?.innerText??'').trim();
if(!state.installed && window.addEventListener){
 state.installed=true;
 window.addEventListener('wheel',()=>state.inside=true,{passive:true,capture:true});
 const style=document.createElement('style');
 style.textContent='html,body,body *,body *::before,body *::after{cursor:default!important}';
 document.head.appendChild(style);
}
if(op==='status'&&state.inside){state.inside=false;return 'Scroll: Inside'}
if(op==='scroll'){
 let remaining=value;
 for(let e=document.elementFromPoint(innerWidth/2,innerHeight/2);e&&remaining;e=e.parentElement){
  if(e.scrollHeight<=e.clientHeight||!(e===document.scrollingElement||/auto|scroll|overlay/.test(getComputedStyle(e).overflowY)))continue;
  const old=e.scrollTop;
  e.scrollBy({top:remaining,behavior:'instant'});
  remaining-=e.scrollTop-old;
 }
 return state.status;
}
// Track only the phone-owned part of the active draft.
function syncText(e,next){
 const raw=e.value??e.innerText??'';
 const old=state.remote;
 if(old&&old.value===next&&raw===old.rendered)return;
 let base=raw.trim()?raw:'',tail='';
 if(old&&raw===old.rendered){base=old.base;tail=old.tail}
 else if(old&&old.rendered&&raw.startsWith(old.rendered)){
  base=old.base;tail=raw.slice(old.rendered.length);
 }else if(old&&raw.trim())throw Error('Draft changed');
 const text=base+(base&&!/\s$/.test(base)&&next?' ':'')+next+tail;
 if(text!==raw){
  e.focus();
  if(e.tagName==='TEXTAREA'){
   Object.getOwnPropertyDescriptor(HTMLTextAreaElement.prototype,'value').set.call(e,text);
   e.dispatchEvent(new Event('input',{bubbles:true}));
  }else{
   const selection=getSelection();
   selection.selectAllChildren(e);
   if(text.startsWith(raw)&&raw){
    selection.collapseToEnd();
    if(!document.execCommand('insertText',false,text.slice(raw.length)))throw Error('Insert');
   }else if(!document.execCommand(text?'insertText':'delete',false,text))throw Error('Edit');
  }
 }
 state.remote=next?{base,tail,value:next,rendered:e.value??e.innerText??''}:null;
}
if(op==='draftCommit'){state.remote=null;return state.status}
if(op==='draft'){
 if(state.busy||stop()||state.starting||!editor())return 'Check draft';
 try{syncText(editor(),value);return state.status='Ready'}catch{return state.status='Check draft'}
}
if(state.busy&&op!=='clear')return state.status;
if(op==='clear'){
 if(state.status==='Clearing')return state.status;
 state.generation=(state.generation||0)+1;
 state.remote=null;state.image=false;state.file=null;state.deadline=0;
}
const generation=state.generation;
function checkCurrent(){if(generation!==state.generation)throw Error('Cancelled')}
function attach(){
 const e=editor();
 if(!e||!state.file)return;
 const transfer=new DataTransfer();
 transfer.items.add(state.file);
 state.before=previews();
 e.focus();
 e.dispatchEvent(new ClipboardEvent('paste',{clipboardData:transfer,bubbles:true,cancelable:true,composed:true}));
 state.file=null;
 state.deadline=Date.now()+15000;
}
if(op==='shot'){
 try{
  const bytes=Uint8Array.from(atob(value),c=>c.charCodeAt(0));
  state.file=new File([bytes],'screenshot.png',{type:'image/png'});
  state.image=true;state.status='Attaching';
  if(!stop())attach();
 }catch{state.status='Check attachment'}
 return state.status;
}
if(op==='status'){
 if(state.image&&!stop()){
  if(state.file&&editor())attach();
  if(!state.file) return state.status=previews()>state.before?'Image attached':Date.now()>state.deadline?'Check attachment':'Attaching';
 }
 if(stop()){state.starting=false;state.listening=true;state.status='Listening'}
 else if(state.starting && Date.now()-state.since>5500){state.starting=false;state.status='Check mic'}
 else if(state.listening && (ready(mic())||ready(send())) && Date.now()-state.since>2000){state.listening=false;state.status='Stopped'}
 return state.status
}
if(op==='listen'){
 if(stop()||state.listening)return 'Listening';
 if(state.starting)return 'Starting mic';
 const b=mic();
 if(!ready(b))return state.status='Mic unavailable';
 state.since=Date.now();
 const rect=b.getBoundingClientRect();
 const x=Math.round(rect.left+rect.width/2),y=Math.round(rect.top+rect.height/2);
 if(!b.contains(document.elementFromPoint(x,y)))return state.status='Check mic';
 state.starting=true;state.status='Starting mic';
 return [x,y]
}
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
async function waitFor(test,ms){
 const end=Date.now()+ms;
 do{checkCurrent();const result=test();if(result)return result;await sleep(120)}while(Date.now()<end);
 throw Error('Check draft')
}
async function clearDraft(){
 const e=await waitFor(editor,5000);
 const root=draftRoot(e);
 const remove=()=>root?.querySelector(removeSelector);
 if(content(e)){
  e.focus();
  if(e.tagName==='TEXTAREA'){
   Object.getOwnPropertyDescriptor(HTMLTextAreaElement.prototype,'value').set.call(e,'');
   e.dispatchEvent(new Event('input',{bubbles:true}));
  }else{
   const selection=getSelection();
   selection.selectAllChildren(e);
   document.execCommand('delete',false,null);
  }
 }
 let quiet=0;
 for(let i=0;i<40;i++){
  await sleep(120);
  if(editor()!==e)throw Error('Composer changed');
  const button=remove();
  if(button&&ready(button)){
   button.click();
   await waitFor(()=>remove()!==button,2000);
   quiet=0;
  }else if(!button&&!previews()&&!content(e)){
   if(++quiet>=5)return 'Draft cleared';
  }else quiet=0;
 }
 throw Error('Check draft')
}
async function submit(){
 let b=stop();
 if(state.starting&&!b){
  await waitFor(()=>stop()||(ready(send())&&content(editor())),5500);
  b=stop();
 }
 state.starting=false;

 if(b){
  const finish=await waitFor(()=>{const control=stop();return ready(control)&&control},5500);
  finish.click();
  await waitFor(()=>!stop(),25000);
  await sleep(800)
 }
 state.listening=false;
 if(op==='cancel')return 'Stopped';
 if(b && op==='clear')await waitFor(editor,25000);
 checkCurrent();
 if(op==='clear')return clearDraft();
 if(state.image){
  if(state.file){await waitFor(editor,5000);attach()}
  await waitFor(()=>previews()>state.before,15000);
  await sleep(450);
 }
 checkCurrent();
 if(value.trim()&&state.remote){
  const e=await waitFor(editor,5000);
  if(state.remote.value!==value||!content(e).includes(value.trim()))syncText(e,value);
 }else if(value.trim()){
  const e=await waitFor(editor,5000);
  e.focus();
  const append=(content(e)?' ':'')+value;
  if(e.tagName==='TEXTAREA'){
   Object.getOwnPropertyDescriptor(HTMLTextAreaElement.prototype,'value').set.call(e,e.value+append);
   e.dispatchEvent(new Event('input',{bubbles:true}))
  }else{
   const s=getSelection();s.selectAllChildren(e);s.collapseToEnd();
   if(!document.execCommand('insertText',false,append))throw Error('Check draft')
  }
 }
 let previous='',changed=Date.now();
 const button=await waitFor(()=>{
  const text=content(editor());
  if(text!==previous){previous=text;changed=Date.now()}
  const btn=send();
  return (text||state.image) && (!state.image||previews()>state.before) && (!value.trim()||text.replace(/\s+/g,' ').includes(value.trim().replace(/\s+/g,' '))) && Date.now()-changed>(b?900:200)&&ready(btn)&&!stop()&&btn
 },30000);
 checkCurrent();button.click();state.image=false;
 if(typeof requestId==='number' && requestId){
  await waitFor(()=>{const e=editor();return e&&!content(e)},12000);
  state.remote=null;
  return 'Sent #'+requestId;
 }
 state.remote=null;return 'Send clicked'
}
state.busy=true;state.status=op==='clear'?'Clearing':'Preparing';
submit().then(msg=>{if(generation===state.generation)state.status=msg},()=>{if(generation!==state.generation)return;state.status=state.image?'Check attachment':'Check draft';state.image=false;state.file=null}).finally(()=>{if(generation===state.generation)state.busy=false});
return state.status;

