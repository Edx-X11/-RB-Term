#!/usr/bin/env bash
# What CI shows in RB-Term's screenshots: the colours and a few things a shell does.
printf '\e[1;35mRB-Term\e[0m in \e[38;2;231;163;173mE_DX Rose\e[0m\n\n'
for i in 0 1 2 3 4 5 6 7; do printf '\e[4%sm   \e[0m' "$i"; done; printf '\n'
for i in 0 1 2 3 4 5 6 7; do printf '\e[10%sm   \e[0m' "$i"; done; printf '\n\n'
printf '\e[31mred \e[32mgreen \e[33myellow \e[34mblue \e[35mmagenta \e[36mcyan\e[0m\n'
printf '\e[1mbold\e[0m \e[3mitalic\e[0m \e[4munderline\e[0m \e[9mstrike\e[0m \e[7mreverse\e[0m\n'
printf 'Unicode: £ ¬ é 中文 ✿ →\n\n'
printf '\e[32mtester@rbiplane\e[0m:\e[34m~\e[0m$ ls\n'
printf '\e[1;34mDesktop\e[0m  \e[1;34mDocuments\e[0m  \e[1;34mProjects\e[0m  notes.md  \e[32mrun.sh\e[0m\n'
sleep 30
