# Hospital Management System — OS Task 1

A terminal-based C program demonstrating Linux file management and permissions for three roles:
- Administrator: Linux `root`
- Doctors: members of `hospitaldoctors`
- Patients: members of `hospitalpatients`

## Requirements covered

The menu implements the ten required operations from the assignment:
1. List files/directories (`ls`)
2. Change permissions (`chmod`, administrator only)
3. Create/delete files and directories (`touch`, `mkdir`, `rm`, `rmdir`)
4. Create symbolic links (`ln -s`, administrator only)
5. Copy files/directories (`cp`)
6. Move files/directories (`mv`)
7. Redirection to create/update files (`>` overwrite and `>>` append)
8. Aliases: add (saved in `~/.bashrc`), list, and run
9. View file content (`cat`, `head`, `tail`)
10. Find files by name (`find`) or by content (`grep`)

The menu repeats until the user chooses `0` (Exit). Invalid input (letters, empty line, numbers out of range) shows an error and the menu stays open.

## Directory structure and permissions

| Path | Owner:Group | Mode | Who can use it |
|------|-------------|------|----------------|
| `/hospital/admin` | root:root | 700 | Administrator only |
| `/hospital/doctors` | root:hospitaldoctors | 2770 | Doctors (read/write) |
| `/hospital/patients` | root:hospitaldoctors | 751 | Doctors list it; patients can only pass through it |
| `/hospital/patients/patientN` | patientN:hospitaldoctors | 2770 | That patient and the doctors |
| `/hospital/policies` | root:root | 755 | Everybody reads; only root writes |

The program sets `umask(002)`, so new files are `664`: the owner and the `hospitaldoctors` group can write (doctors can update treatment logs), everybody else can only read, and other patients are still blocked by the directory permissions.

## 1. Open the project

Open the `Hospital_OS_Project` folder in VS Code and use an Ubuntu/Linux terminal (not PowerShell).

## 2. Run the setup script

```bash
sudo bash setup.sh
```

It creates the groups, the accounts `doctor1`, `patient1`, `patient2` (it asks you to set their passwords), the folders above, and sample files. The Administrator is the Linux `root` account.

**Note:** this script creates system users and `/hospital`. Run it only in your own Ubuntu environment.

## 3. Compile and install

```bash
sudo apt update
sudo apt install build-essential -y
make
sudo make install
```

## 4. Run

Administrator:

```bash
sudo hospital
```

Doctor:

```bash
su - doctor1
hospital
```

Patient:

```bash
su - patient1
hospital
```

Type `exit` to return to your original account. Do not run the doctor or patient program with `sudo`, because that would give it administrator privileges.

## 5. Suggested demonstration

1. As `patient1`: option 1 on `patients/patient1` works.
2. As `patient1`: option 1 on `patients/patient2` is refused, and so is `admin`.
3. As `patient1`: option 7 to append a note to `patients/patient1/record.txt`, then option 9 to view it.
4. As `doctor1`: list `doctors` and `patients/patient1`, append a treatment note to a patient's record.
5. As `root`: option 2 (`chmod`), option 4 (create a link `doctors/policy_link` to `policies/hospital_policy.txt`).
6. As `doctor1`: view `doctors/policy_link` through the link.
7. Try create, copy, move, aliases, `find` and `grep` (option 10, search by content).
8. Show that the menu returns after each operation and exits only with `0`.

## Important implementation notes

- The program uses `fork()` + `execvp()` to run Linux utilities without passing user input through a shell. The redirection option passes the text and path to `sh` as arguments, so they cannot inject commands.
- Paths must be relative to `/hospital` and `..` is rejected.
- The program checks the role first, and Linux ownership, groups and directory permissions enforce access again underneath.
- Top-level folders (`admin`, `doctors`, `patients`, `policies`, and each patient's own folder) cannot be deleted from the menu.
- Aliases are restricted to read/list style commands. They are saved in `~/.bashrc` (they work in new shells) and can also be run from the menu.
- Some operations fail when the Linux user lacks permission. That is expected and shows the access control working.

## Cleanup (optional)

```bash
sudo userdel -r doctor1
sudo userdel -r patient1
sudo userdel -r patient2
sudo groupdel hospitaldoctors
sudo groupdel hospitalpatients
sudo rm -r /hospital
```

Only run cleanup if you are sure you no longer need the project data.
