必须在 linux 下使用<br>
编译
```shell
make cfs
```
运行
```shell
mkdir -p mnt
./cfs -f mnt
```
另一个终端中测试
```shell
ls -l mnt
cat mnt/hello.txt
touch mnt/a.txt
echo hello > mnt/a.txt
cat mnt/a.txt
rm mnt/a.txt
ls -l mnt
```
编译
```shell
make gofs
```
运行
```shell
mkdir -p mnt
./gofs mnt
```
另外一个终端里测试
```shell
ls -l mnt
cat mnt/hello.txt
```
卸载挂载(其他终端不要占用文件夹)
```shell
fusermount -u mnt
```