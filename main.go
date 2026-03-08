package main

import (
	"context"
	"os"
	"syscall"

	"github.com/hanwen/go-fuse/v2/fs"
	"github.com/hanwen/go-fuse/v2/fuse"
)

type Root struct {
	fs.Inode
}

func (r *Root) Getattr(ctx context.Context, fh fs.FileHandle, out *fuse.AttrOut) syscall.Errno {
	out.Mode = syscall.S_IFDIR | 0755
	return 0
}

func (r *Root) Create(ctx context.Context, name string, flags uint32, mode uint32, out *fuse.EntryOut) (*fs.Inode, fs.FileHandle, uint32, syscall.Errno) {
	perm := mode & 0777
	if perm == 0 {
		perm = 0644
	}
	child := r.NewInode(ctx, &fs.MemRegularFile{
		Data: nil,
		Attr: fuse.Attr{Mode: perm},
	}, fs.StableAttr{Mode: syscall.S_IFREG})
	return child, nil, 0, 0
}

func (r *Root) Mkdir(ctx context.Context, name string, mode uint32, out *fuse.EntryOut) (*fs.Inode, syscall.Errno) {
	return nil, syscall.ENOTSUP
}

func (r *Root) Unlink(ctx context.Context, name string) syscall.Errno {
	child := r.GetChild(name)
	if child == nil {
		return syscall.ENOENT
	}
	if child.Mode()&syscall.S_IFMT == syscall.S_IFDIR {
		return syscall.EISDIR
	}
	ok, _ := r.RmChild(name)
	if !ok {
		return syscall.ENOENT
	}
	return 0
}

func (r *Root) Rename(ctx context.Context, name string, newParent fs.InodeEmbedder, newName string, flags uint32) syscall.Errno {
	if flags != 0 {
		return syscall.ENOTSUP
	}
	parent, ok := newParent.(*Root)
	if !ok || parent != r {
		return syscall.EXDEV
	}
	if r.GetChild(name) == nil {
		return syscall.ENOENT
	}
	if !r.MvChild(name, &parent.Inode, newName, true) {
		return syscall.EIO
	}
	return 0
}

func main() {
	if len(os.Args) != 2 {
		panic("need mount_point")
	}
	server, err := fs.Mount(os.Args[1], &Root{}, &fs.Options{})
	HandleErr(err)
	server.Wait()
}
