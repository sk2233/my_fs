package main

import (
	"context"
	"os"
	"syscall"

	"github.com/hanwen/go-fuse/v2/fs"
	"github.com/hanwen/go-fuse/v2/fuse"
)

type File struct { // 相当于文件
	fs.Inode
}

func (f *File) Getattr(ctx context.Context, fh fs.FileHandle, out *fuse.AttrOut) syscall.Errno {
	data := []byte("Hello from Go FUSE!\n")
	out.Mode = 0644 | syscall.S_IFREG
	out.Size = uint64(len(data))
	return 0
}

func (f *File) Open(ctx context.Context, flags uint32) (fs.FileHandle, uint32, syscall.Errno) {
	return nil, fuse.FOPEN_DIRECT_IO, 0
}

func (f *File) Read(ctx context.Context, dest []byte, off int64) (fuse.ReadResult, syscall.Errno) {
	data := []byte("Hello from Go FUSE!\n")
	if off >= int64(len(data)) {
		return fuse.ReadResultData(nil), 0
	}
	end := int(off) + len(dest)
	if end > len(data) {
		end = len(data)
	}
	return fuse.ReadResultData(data[off:end]), 0
}

type Root struct { // 相当于目录
	fs.Inode
}

func (r *Root) OnAdd(ctx context.Context) {
	child := r.NewPersistentInode(ctx, &File{}, fs.StableAttr{Mode: syscall.S_IFREG})
	r.AddChild("hello.txt", child, false)
}

func (r *Root) Getattr(ctx context.Context, fh fs.FileHandle, out *fuse.AttrOut) syscall.Errno {
	out.Mode = 0755 | syscall.S_IFDIR
	return 0
}

func main() {
	if len(os.Args) != 2 {
		panic("need mount_point")
	}

	server, err := fs.Mount(os.Args[1], &Root{}, nil)
	HandleErr(err)
	server.Wait()
}
