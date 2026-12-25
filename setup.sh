#!/usr/bin/env bash
set -euo pipefail

if [[ $EUID -ne 0 ]]; then
  echo "Please run this script with sudo:"
  echo "  sudo bash setup.sh"
  exit 1
fi

echo "=== Hospital OS Project setup ==="

# Create groups.
getent group hospitaldoctors >/dev/null || groupadd hospitaldoctors
getent group hospitalpatients >/dev/null || groupadd hospitalpatients

# Create project accounts if they do not already exist.
create_user() {
  local username="$1"
  local group="$2"
  if ! id "$username" >/dev/null 2>&1; then
    useradd -m -s /bin/bash -g "$group" "$username"
    echo "Created user: $username"
  else
    usermod -aG "$group" "$username"
    echo "User already exists; ensured group membership: $username"
  fi
}

create_user doctor1 hospitaldoctors
create_user patient1 hospitalpatients
create_user patient2 hospitalpatients

# The administrator is the Linux root account (sudo).
mkdir -p /hospital/admin /hospital/doctors /hospital/policies \
         /hospital/patients/patient1 /hospital/patients/patient2

# /hospital: everybody can enter it.
chown root:root /hospital
chmod 755 /hospital

# Admin area: root only.
chown root:root /hospital/admin
chmod 700 /hospital/admin

# Shared read-only policies: everybody reads, only root writes.
chown root:root /hospital/policies
chmod 755 /hospital/policies

# Doctors area: doctors read/write; patients cannot enter.
chown root:hospitaldoctors /hospital/doctors
chmod 2770 /hospital/doctors

# /hospital/patients: doctors can list it; patients can only pass through it
# (execute only), so a patient cannot list the names of other patients.
chown root:hospitaldoctors /hospital/patients
chmod 751 /hospital/patients

# Each patient folder: owned by the patient, group = doctors, setgid bit.
chown patient1:hospitaldoctors /hospital/patients/patient1
chmod 2770 /hospital/patients/patient1

chown patient2:hospitaldoctors /hospital/patients/patient2
chmod 2770 /hospital/patients/patient2

# Sample files for demonstration.
cat > /hospital/admin/admin_notes.txt <<'EOF'
Admin Notes
Confidential administrative file. Only root can read it.
EOF

cat > /hospital/policies/hospital_policy.txt <<'EOF'
Hospital Policy
Only authorized staff can access administrative files.
Patients may only access their own records.
EOF

cat > /hospital/doctors/doctor_notes.txt <<'EOF'
Doctor Notes
Sample shared notes for the medical team.
EOF

cat > /hospital/patients/patient1/record.txt <<'EOF'
Patient: patient1
Record: Sample patient record for OS permissions demonstration.
EOF

cat > /hospital/patients/patient2/record.txt <<'EOF'
Patient: patient2
Record: Sample patient record for OS permissions demonstration.
EOF

chown root:root /hospital/admin/admin_notes.txt
chmod 600 /hospital/admin/admin_notes.txt

chown root:root /hospital/policies/hospital_policy.txt
chmod 644 /hospital/policies/hospital_policy.txt

chown doctor1:hospitaldoctors /hospital/doctors/doctor_notes.txt
chmod 664 /hospital/doctors/doctor_notes.txt

chown patient1:hospitaldoctors /hospital/patients/patient1/record.txt
chmod 664 /hospital/patients/patient1/record.txt

chown patient2:hospitaldoctors /hospital/patients/patient2/record.txt
chmod 664 /hospital/patients/patient2/record.txt

echo
echo "Setup completed."
echo "Accounts:"
echo "  Administrator: root (use sudo to launch)"
echo "  Doctor:        doctor1"
echo "  Patients:      patient1, patient2"
echo

if [[ "${SKIP_PASSWD:-0}" == "1" ]]; then
  echo "SKIP_PASSWD=1: not setting passwords."
else
  echo "Set passwords for the demo accounts now:"
  passwd doctor1
  passwd patient1
  passwd patient2
fi

echo
echo "Next steps:"
echo "  make"
echo "  sudo make install        # installs /usr/local/bin/hospital"
echo "Run as admin:   sudo hospital"
echo "Run as doctor:  su - doctor1     then   hospital"
echo "Run as patient: su - patient1    then   hospital"
