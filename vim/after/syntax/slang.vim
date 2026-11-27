" Extra rules for SoundB0ard .sb files (filetype=slang).
" '//' comments anywhere on a line, '#' comments only at the start of a line
" ('#' mid-line is the process operator, e.g. p1 # comp).
syn match sbComment "//.*$" contains=@Spell
syn match sbComment "^\s*#.*$" contains=@Spell
hi def link sbComment Comment
