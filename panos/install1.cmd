$ .key Dir[adfs::0.$.micropy]
$ . Install MicroPython on a hard disc from its two floppies. With this
$ . one, disc 1, in drive 0:
$ .    install                         to adfs::0.$.micropy
$ .    install -dir adfs::0.$.python   or to another directory
$ . Then it asks for disc 2, whose install finishes the job.
$ create -dir <Dir>
$ copy dfs::0.part1-rif -to <Dir> -force
$ copy dfs::0.lines-txt -to <Dir>.lines-py -force
$ copy dfs::0.sound-txt -to <Dir>.sound-py -force
$ copy dfs::0.point-txt -to <Dir>.point-py -force
$ copy dfs::0.readme-txt -to <Dir> -force
$ .echo Now put disc 2 in drive 0, and type: dfs::0.install -dir <Dir>
