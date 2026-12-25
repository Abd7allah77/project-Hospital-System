# Hospital Management System — Operating System Tasks

مشروع مرجعي تعليمي يعمل على Ubuntu/Linux، ويحتوي على الجزأين الموجودين في ورقة الدكتور:

- **Task 1:** Hospital System بلغة C، بقائمة من 10 عمليات، وتعود القائمة بعد كل عملية حتى اختيار Exit.
- **Task 2:** خوارزمية CPU Scheduling باستخدام FCFS، مع إدخال عدد العمليات وبياناتها وحساب Waiting Time وTurnaround Time وResponse Time والمتوسطات.

> **مهم بخصوص ورقة الدكتور:** الورقة تحذر من تسليم عمل منسوخ. استخدم المشروع لفهم التنفيذ والتجربة، واقرأ الكود وعدّله بنفسك بما تستطيع شرحه. لا تقدمه على أنه عملك دون فهمه أو دون الالتزام بسياسة المادة.

## 1) المتطلبات

- Ubuntu Linux.
- صلاحية `sudo` على حساب Ubuntu الحالي.
- اتصال بالإنترنت عند تثبيت أدوات البناء أول مرة.
- حزمة `build-essential` التي تتضمن GCC.

> **ملاحظة الاختبار:** تمت مراجعة وبناء المشروع واختباره في Debian 13 Linux. لم يُختبر بعد على نسخة Ubuntu الخاصة بك؛ نفّذ خطوات الإعداد أدناه على Ubuntu قبل التسليم.

## 2) تثبيت المشروع لأول مرة

افتح Terminal داخل مجلد المشروع، ثم نفّذ الأوامر بالترتيب:

```bash
sudo apt update
sudo apt install build-essential -y
bash scripts/build.sh
sudo bash scripts/setup.sh
```

ماذا يفعل `setup.sh`؟

1. ينشئ مجموعتي Linux: `hospital_doctors` و`hospital_patients`.
2. ينشئ حسابات تجريبية عند عدم وجودها: `hospital_doctor1` و`hospital_doctor2` و`hospital_patient1` و`hospital_patient2`.
3. ينشئ بنية الملفات المطلوبة تحت `/hospital`.
4. يطبق صلاحيات Linux على مجلدات الإدارة والأطباء والمرضى.
5. ينشئ سجلات تجريبية غير حقيقية للاختبار.
6. يترجم برنامجي C ويثبتهما في `/usr/local/bin`.

لا يضع الإعداد كلمات مرور لهذه الحسابات. لتعيين كلمات مرور وتسجيل الدخول إليها كحسابات Linux مستقلة، استخدم مثلًا:

```bash
sudo passwd hospital_doctor1
sudo passwd hospital_patient1
```

ليس مطلوبًا تعيين كلمة مرور لاختبارها من خلال أوامر `sudo -u` الموضحة أدناه.

## 3) تشغيل Hospital System حسب نوع المستخدم

شغّل هذه الأوامر من حساب Ubuntu العادي الذي يملك صلاحية sudo، وليس بعد التحول الدائم إلى root:

```bash
bash scripts/run.sh admin
```

يفتح البرنامج بدور **Administrator (root)**.

```bash
bash scripts/run.sh hospital_doctor1
```

يفتح البرنامج بحساب **Doctor** تجريبي.

```bash
bash scripts/run.sh hospital_patient1
```

يفتح البرنامج بحساب **Patient** تجريبي.

للتجربة بحسابات إضافية:

```bash
bash scripts/run.sh hospital_doctor2
bash scripts/run.sh hospital_patient2
```

القائمة تعرض الخيارات من 1 إلى 10، وتبقى تعمل بعد تنفيذ كل اختيار. للخروج اختر `0`.

## 4) تشغيل Task 2 — FCFS Scheduling

```bash
bash scripts/run.sh fcfs
```

أدخل عدد العمليات من 1 إلى 100، ثم Arrival Time وBurst Time لكل عملية. البرنامج يرتب العمليات حسب Arrival Time، ويحسب لكل عملية:

- Waiting Time
- Turnaround Time
- Response Time

وفي النهاية يعرض Average Waiting Time وAverage Turnaround Time وAverage Response Time.

## 5) بنية المجلدات وصلاحيات المستخدمين

```text
/hospital
├── admin/       # ملفات الإدارة — root فقط
├── doctors/     # ملفات الأطباء وسجلات العلاج — مجموعة hospital_doctors
├── patients/    # مجلد مستقل لكل مريض
│   ├── hospital_patient1/
│   └── hospital_patient2/
└── shared/      # سياسة المستشفى المشتركة للقراءة
```

- **Administrator:** يعمل بامتيازات root، ويستطيع إدارة كل المجلدات وتعديل الصلاحيات وإنشاء symbolic links.
- **Doctors:** أعضاء مجموعة `hospital_doctors`؛ يستطيعون إدارة مجلد doctors وقراءة/إدارة سجلات المرضى لأغراض المراجعة والنسخ والتنظيم، ولا يستطيعون دخول admin.
- **Patients:** لكل حساب مجلد شخصي باسمه. يستطيع المريض العمل داخل مجلده فقط، ولا يستطيع الوصول إلى مجلد مريض آخر. يستطيع الأطباء قراءة سجلات المرضى وإدارة إدخالات المجلد اللازمة للنسخ وإعادة التنظيم، بينما تبقى ملفات السجل نفسها قابلة للكتابة من المريض وroot فقط.

هذا التصميم يحقق وصول الطبيب إلى سجلات المرضى كما تطلب مهام النسخ وإعادة التنظيم والبحث، مع عزل المرضى عن بعضهم.

## 6) ملاحظات تشغيل مهمة

- في الخيار **3**، حذف المجلد يتم باستخدام `rmdir`، ولذلك يجب أن يكون المجلد فارغًا.
- في الخيار **7**، الاختيار 1 ينفذ إعادة كتابة الملف باستخدام `>`، والاختيار 2 يضيف في نهايته باستخدام `>>`.
- في الخيار **2**، اكتب `.` لاستهداف مجلد `/hospital` نفسه، أو اكتب مسارًا نسبيًا مثل `doctors/treatment_log.txt`.
- في الخيار **8**، يحفظ البرنامج Alias مناسبًا للدور في `~/.bash_aliases`. لتفعيله في Terminal افتحها أو نفّذ:

```bash
source ~/.bash_aliases
```

ثم نفّذ اسم الـ alias الذي أنشأه البرنامج، مثل `hdoctors` للطبيب.
- في الخيارين **5** و**6**، اكتب المسارات نسبةً إلى `/hospital`، ولا تكتب `/hospital` نفسه في بداية المسار. مثال: `patients/hospital_patient1/medical_record.txt`.
- لا تحذف مجلد `/hospital` يدويًا أثناء الاختبار؛ لأنه يحتوي على ملفات الحسابات التجريبية.

## 7) إعادة البناء أو إزالة البرامج

لإعادة ترجمة الملفات بعد أي تعديل:

```bash
bash scripts/build.sh
sudo bash scripts/setup.sh
```

إزالة ملفات البرامج التنفيذية:

```bash
sudo rm -f /usr/local/bin/hospital_system /usr/local/bin/fcfs_scheduling
```

إزالة حسابات ومجلدات المشروع تحتاج قرارًا يدويًا؛ لا يحذفها المشروع تلقائيًا حتى لا يمسح بيانات مستخدم أو ملفات موجودة دون قصد.
