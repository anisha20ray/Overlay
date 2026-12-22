const editor=()=>find('rich-textarea .ql-editor[contenteditable=true],div[contenteditable=true][role=textbox]');
const mic=()=>find('button[aria-label="Microphone" i],button[aria-label*="voice input" i],button[aria-label*="Talk" i],button.mic-button,button[data-test-id="speech-dictation-mic-button"],button:has(mat-icon[fonticon="mic"]),button[aria-label*="Use microphone" i],button[aria-label*="Start listening" i],button[aria-label="Voice input" i]');
const stop=()=>find('button[aria-label*="Stop listening" i],button[aria-label*="Stop voice" i],button.mic-button[aria-pressed=true],button[aria-label*="Stop dictation" i],button[data-test-id="speech-dictation-mic-button"][aria-pressed=true],button[aria-label*="Stop microphone" i],button[aria-label*="Stop recording" i],button[aria-label*="Turn off microphone" i]');
const send=()=>find('button.send-button,button[aria-label="Send message" i],button[aria-label="Send" i]');

const previews=()=>document.querySelectorAll('input-area-v2 button[aria-label*="Remove" i],button[aria-label*="Remove attachment" i],button[aria-label*="Remove file" i],file-preview,upload-file-preview,.attachment-preview').length;

const draftRoot=e=>e.closest('input-area-v2,input-area,.input-area-container,form');
const removeSelector='button[aria-label*="Remove attachment" i],button[aria-label*="Remove file" i],button[aria-label*="Remove image" i],button[aria-label="Remove" i],button[mattooltip*="Remove file" i],file-preview button[aria-label*="delete" i],button[data-test-id="remove-file-button"]';
