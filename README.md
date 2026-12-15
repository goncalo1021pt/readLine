# readLine

> My own version of GNU readline: shows a prompt and lets you edit the line as you type.

I started it in 2024 for 42's minishell and never finished it. This is a rewrite from scratch, and
**it isn't usable yet**. The original is in the history, up to commit
[`ec82f2e`](https://github.com/goncalo1021pt/readLine/tree/ec82f2e).

## Progress

- [x] Project setup and raw mode
- [x] Reading keys
- [x] Drawing the line
- [ ] `ft_readline()`
- [ ] History
- [ ] Shortcuts
- [ ] Search and tab completion

## Build

```sh
git clone --recurse-submodules https://github.com/goncalo1021pt/readLine.git
cd readLine
make
```

This makes `libftreadline.a` and `libft/libft.a`. Programs need both, in that order.

See [CONTRIBUTING.md](CONTRIBUTING.md) for tests and the pull request workflow.
