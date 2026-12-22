const fs=require('node:fs'),assert=require('node:assert/strict');
const read=f=>fs.readFileSync(f,'utf8');
const wait=ms=>new Promise(r=>setTimeout(r,ms));
global.DataTransfer=class{items={add:file=>assert.equal(file.type,'image/png')}};
global.ClipboardEvent=class{constructor(type){this.type=type}};
async function test(site){
 let images=0;
 const chat=site==='chatgpt';
 let micAvailable=true,sent=[],listening=false,editor={innerText:'draft',focus(){}};
 const visible=o=>Object.assign(o,{getAttribute:()=>null,getClientRects:()=>[1]});
 const stop=visible({click(){listening=false;editor.innerText+=' transcript'}});
 const send=visible({click(){sent.push(editor.innerText)}});
 const mic=visible({getBoundingClientRect:()=>({left:90,top:90,width:20,height:20}),contains:o=>o===mic,click(){listening=true}});
 const container=(parentElement,scrollTop)=>({parentElement,scrollTop,scrollHeight:200,clientHeight:100,scrollBy({top}){this.scrollTop=Math.max(0,Math.min(100,this.scrollTop+top))}});
 const parent=container(null,0),child=container(parent,90);
 let selected=false;
 const document={elementFromPoint:x=>x===100?mic:child,execCommand(a,b,text){if(a==="delete")editor.innerText="";else editor.innerText=(selected?"":editor.innerText)+text;selected=false;return true},
 querySelectorAll(q){
  if(q.includes('Remove'))return Array(images).fill({});
  if(q.includes(chat?'prompt-textarea':'rich-textarea'))return [visible(editor)];
  if(q.includes(chat?'Submit dictation':'Stop listening'))return listening?[stop]:[];
  if(q.includes(chat?'Dictate':'Use microphone'))return !listening&&micAvailable?[mic]:[];
  if(q.includes('send-button'))return [send];
  return []
 }};
 const fn=new Function('window','document','getComputedStyle','innerWidth','innerHeight','getSelection','op','value','requestId',read(site+'.js')+'\n'+read('bridge.js'));
 const window={};
 const run=(op,v='',id=0)=>fn(window,document,()=>({overflowY:'auto'}),900,600,()=>({selectAllChildren(){selected=true},collapseToEnd(){selected=false}}),op,v,id);
 run('scroll',50);assert.equal(child.scrollTop,100);assert.equal(parent.scrollTop,40);
 run('scroll',-130);assert.equal(parent.scrollTop,10);
 assert.deepEqual(run('listen'),[100,100]);assert.equal(run('status'),'Starting mic');mic.click();assert.equal(run('status'),'Listening');run('askAI');run('askAI');
 await wait(2100);assert.deepEqual(sent,['draft transcript']);
 run('askAI','hello');await wait(500);assert.equal(sent[1],'draft transcript hello');
 editor.innerText='';
 editor.dispatchEvent=e=>{assert.equal(e.type,'paste');images++};
 assert.equal(run('shot','aQ=='),'Attaching');
 assert.equal(run('status'),'Image attached');
 assert.equal(sent.length,2);
 run('askAI');await wait(950);assert.equal(sent.length,3);
 images=0;mic.click();run('status');run('shot','aQ==');assert.equal(images,0);
 run('askAI');await wait(2600);assert.equal(images,1);assert.equal(sent.length,4);
 const buttons=[visible({click(){images--;buttons.shift()}}),visible({click(){images--;buttons.shift()}})];
 images=2;
 editor.closest=()=>({querySelector:()=>buttons[0]});
 run('askAI');assert.equal(run('clear'),'Clearing');
 await wait(1150);assert.equal(run('status'),'Draft cleared');
 assert.equal(images,0);assert.equal(editor.innerText,'');assert.equal(sent.length,4);
 editor.innerText='transcript';
 run('draft','a');run('draft','ab');assert.equal(editor.innerText,'transcript ab');
 run('draft','a');assert.equal(editor.innerText,'transcript a');
 run('draft','');assert.equal(editor.innerText,'transcript');
 run('draft','hello');run('draft','hello');run('askAI','hello');
 await wait(550);assert.equal(sent[4],'transcript hello');
 editor.innerText='';run('draft','Next');assert.equal(editor.innerText,'Next');
 run('askAI','');await wait(550);assert.equal(sent[5],'Next');
 editor.innerText='';run('draft','C');run('draft','C+');run('draft','C++');assert.equal(editor.innerText,'C++');
 // A completed dictation may leave a send button but no dictation controls.
 micAvailable=false;window.__overlayState.listening=true;
 send.click=()=>{sent.push(editor.innerText);editor.innerText=''};
 run('askAI','C++',42);await wait(550);
 assert.equal(run('status'),'Sent #42');assert.equal(sent.at(-1),'C++');
 console.log(site,'passed');
}
new Function(read('phone.html').split('<script>')[1].split('</script>')[0]);
JSON.parse(read('shortcuts.json'));JSON.parse(read('vcpkg.json'));
Promise.all([test('chatgpt'),test('gemini')]).catch(e=>{console.error(e);process.exitCode=1});

