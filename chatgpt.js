const editor=()=>find('#prompt-textarea[contenteditable],textarea#prompt-textarea,div.ProseMirror[contenteditable=true]');
const mic=()=>find('button[data-testid="composer-speech-button"],button[aria-label*="Dictate" i],button[data-testid="dictate-button"],button[aria-label="Microphone" i],button[aria-label="Start dictation" i],button[aria-label="Record voice" i]');
const stop=()=>find('button[data-testid="composer-speech-submit-button"],button[aria-label="Submit dictation" i],button[aria-label="Stop dictation" i],button[aria-label="Transcribe" i],button[data-testid="dictation-submit-button"],button[aria-label="Confirm" i][data-testid*="speech"],button[aria-label="Finish dictation" i],button[aria-label="Stop recording" i],button[aria-label="Confirm dictation" i],button[aria-label="Submit recording" i],button[data-testid="composer-submit-dictation"]') ||
 (find('button[aria-label="Cancel dictation" i],button[aria-label="Cancel recording" i]') &&
 find('form button[aria-label="Submit" i],#composer-background button[aria-label="Confirm" i],#composer-background button[aria-label="Submit" i]'));
const send=()=>find('button[data-testid="send-button"],button[aria-label="Send prompt" i],button[aria-label="Send message" i],button#composer-submit-button[aria-label*="send" i],form button[aria-label="Send" i]');

const previews=()=>document.querySelectorAll('form button[aria-label*="Remove" i], [data-testid="composer-attachment"],[data-testid="remove-file-button"],form img[src^="blob:"]').length;

const draftRoot=e=>e.closest('form,[data-testid="composer"],#composer-background');
const removeSelector='button[data-testid="remove-file-button"],button[aria-label*="Remove file" i],button[aria-label*="Remove attachment" i],button[aria-label*="Remove image" i],button[aria-label="Remove" i],[data-testid="composer-attachment"] button[aria-label*="delete" i]';
