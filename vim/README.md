# Vim setup for .sb files

Highlighting, indenting and a few snippet mappings for SoundB0ard scripts.

```
vim/
  ftdetect/sb.vim          .sb files use the slang filetype; indent settings
                           and snippet mappings
  after/syntax/slang.vim   grey out // comments and # comments at line start
```

## Install

Copy the files into `~/.vim`:

```sh
mkdir -p ~/.vim/ftdetect ~/.vim/after/syntax
cp vim/ftdetect/sb.vim ~/.vim/ftdetect/
cp vim/after/syntax/slang.vim ~/.vim/after/syntax/
```

Or symlink them, so edits in the repo take effect straight away:

```sh
mkdir -p ~/.vim/ftdetect ~/.vim/after/syntax
ln -sf "$PWD/vim/ftdetect/sb.vim" ~/.vim/ftdetect/sb.vim
ln -sf "$PWD/vim/after/syntax/slang.vim" ~/.vim/after/syntax/slang.vim
```

Run either from the repo root. Your `~/.vimrc` needs `syntax on`.

For Neovim, use `~/.config/nvim` instead of `~/.vim`.

## What you get

- `.sb` files are highlighted with Vim's built-in S-Lang syntax, which is
  close enough to SoundB0ard's language.
- `// comments` are greyed out anywhere on a line.
- `# comments` are greyed out only at the start of a line. A `#` in the
  middle of a line is the process operator (`p1 # comp`), so it keeps its
  normal colour.
- C-style indenting, without `#` lines jumping to column 0.

Snippet mappings (normal mode), each adds the code on a new line below:

| Keys     | Inserts                                       |
|----------|-----------------------------------------------|
| `Ctrl-G` | `let blah_comp = comp() { setup() {} run() {} }` |
| `Ctrl-M` | `let blah_fn = fn() {}`                       |
| `Ctrl-S` | `for (let i = 0; i < 16; i++) {}`             |

## Notes

- The indent settings and mappings in `ftdetect/sb.vim` apply in every
  file you open in Vim, not just `.sb` files.
- In a terminal, `Ctrl-M` sends the same key code as Enter, so pressing
  Enter in normal mode also inserts the `fn` snippet.
- To check the comment highlighting, put the cursor on a comment and run
  `:echo synIDattr(synID(line('.'), col('.'), 1), 'name')`. It should
  print `sbComment`.
