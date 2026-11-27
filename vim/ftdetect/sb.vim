au BufRead,BufNewFile *.sb  set filetype=slang

set nosmartindent
set cindent
filetype plugin indent on
set cinkeys-=0#
set indentkeys-=0#
autocmd FileType * set cindent "some file types override it

nnoremap <C-G> <Esc>olet blah_comp = comp()<CR>{<CR>setup()<CR>{<CR>}<CR>run()<CR>{<CR>}<CR>}<CR><Esc>
nnoremap <C-M> <Esc>olet blah_fn = fn()<CR>{<CR>}<Esc>
nnoremap <C-S> <Esc>ofor (let i = 0; i < 16; i++) {<CR>}<CR><Esc>
