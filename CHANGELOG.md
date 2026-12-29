# Changes

## Unreleased

- Add folder creation, inline rename and confirmed permanent deletion for
  local and SFTP listings. Simplify the file menus and add Invert selection.
- Add **Show folders before files** in Settings for both file panes.
- Preview themes live in Settings, including eight new colour schemes inspired
  by DeskMD. Transfer status badges, progress bars and icons follow the theme.
- Optionally shorten long filenames in the middle in both panes and the queue.
- Remove redundant pane headings, show a placeholder in empty connection
  selectors, and open local folders automatically.
- Add a per-pane **Show hidden files** option to the file list context menu.
- Add an AUR linfxp-git recipe with commit-based versioning and package metadata.
- Add install.sh to build, test, and install an Arch package with one command;
  only the final installation uses sudo.
- Reserve space for sort arrows and let filenames use spare space in both
  file panes and the queue. All columns support manual resizing and reset.
- Queue transfers in either direction from the left and right file panes
  and refresh the receiving folder after transfers finish.
- Save and reopen named sessions containing both connections and folders.
- Remove introductory GUI prompts, rename Open to Connect, and add directory
  and transfer context menus with queue/dequeue, navigation, clipboard, and
  transfer-management shortcuts.
- Open the Connections dialog from either pane's dropdown to create, edit,
  or assign a saved connection.
- Compare the two displayed directory listings by exact filename, highlighting
  names missing from the opposite pane without recursion or content checks.

## 0.3.0

- Choose This computer in either pane for local browsing, uploads, downloads,
  and local copies. Remote-to-remote jobs retain direct destination-side downloads.
- Desktop transfers use pipelined SFTP with no shell/Python dependency on the
  remote host. They support per-file progress, cancel/resume, removal, empty
  directories, safe publication, and normal destination permissions.
- Desktop transfer checkpoints persist separately from credentials and recover
  interrupted jobs after restart. Keep the application open for local transfers.

## 0.2.1

- Transfer output now uses the destination's original umask, normally producing
  files with mode 0644 and directories with mode 0755. Credential files, job
  metadata, and incomplete downloads remain private. Existing destination
  directory permissions are preserved.

## 0.2.0

- Native Qt interface for direct SFTP downloads to a remote Linux server.
- Independent source/destination profiles, desktop keyring credential storage,
  persisted pane selections, and backups of edited connection settings.
- Sortable directory listings and automatic destination refresh after transfers.
- Individual file queue rows, progress, removal, batch cancellation, and resume.
- Detached remote workers; submitted queues continue when the GUI is closed.
- Arch/Manjaro package build workflow and a desktop launcher.

This is the first packaged release. Development builds previously reported 0.1.0.
