$ .key Dir[adfs::0.$.micropy]
$ . The second half of installing MicroPython from its two floppies:
$ . disc 1's install has put the first part of the program in Dir.
$ . copy appends each file after the first to the one it makes.
$ copy <Dir>.part1-rif,dfs::0.part2-rif -to <Dir>.micropy-rif -force
$ delete <Dir>.part1-rif -noconfirm
$ set dir <Dir>
$ .echo MicroPython is in <Dir>, now the current directory. Type: micropy
