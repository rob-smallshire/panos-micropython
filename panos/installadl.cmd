$ .key Dir[adfs::0.$.micropy],From[adfs::4.$.MicroPy]
$ . Copy MicroPython from its ADFS floppy to a hard disc:
$ .    install                         to adfs::0.$.micropy
$ .    install -dir adfs::0.$.python   or to another directory
$ create -dir <Dir>
$ copy <From>.micropy-rif -to <Dir> -force
$ copy <From>.lines-py -to <Dir> -force
$ copy <From>.sound-py -to <Dir> -force
$ copy <From>.point-py -to <Dir> -force
$ copy <From>.readme-txt -to <Dir> -force
$ set dir <Dir>
$ .echo MicroPython is in <Dir>, now the current directory. Type: micropy
