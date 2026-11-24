#let todo(body) = block(
  width: 100%,
  inset: 9pt,
  radius: 2pt,
  fill: rgb("f6f7f9"),
  stroke: 0.6pt + rgb("aeb6c2"),
  [*Заполнить самостоятельно:* #body],
)

#let title-page(
  university: [],
  faculty: [],
  title: [],
  course: [],
  variant: [],
  author: [],
  group: [],
  teacher: [],
  city: [],
  year: 2026,
) = {
  set text(size: 12pt, font: "Times New Roman", lang: "ru")
  set par(justify: false, first-line-indent: 0pt, leading: 0.55em)

  align(center)[
    Министерство науки и высшего образования Российской Федерации

    #v(5pt)
    *#university*

    #v(5pt)
    #faculty
  ]

  v(1fr)

  align(center)[
    #text(size: 18pt, weight: "bold")[ОТЧЁТ]

    #v(10pt)
    по лабораторной работе

    #v(8pt)
    #text(size: 16pt, weight: "bold")[«#title»]

    #v(8pt)
    по дисциплине «#course»

    #if variant != "" [
      #v(8pt)
      Вариант: #variant
    ]
  ]

  v(1fr)

  grid(
    columns: (42%, 58%),
    column-gutter: 12pt,
    [],
    align(left)[
      *Выполнил:*

      студент группы #group

      #author

      #v(14pt)
      *Проверил:*

      #teacher
    ],
  )

  v(1fr)

  align(center)[#city — #year]
}

#let lab-report(
  university: [],
  faculty: [],
  title: [],
  course: [],
  variant: [],
  author: [],
  group: [],
  teacher: [],
  city: "Санкт-Петербург",
  year: datetime.today().year(),
  body,
) = {
  set document(title: title)
  set page(
    paper: "a4",
    margin: (top: 20mm, bottom: 20mm, left: 30mm, right: 15mm),
    footer: context {
      let current = counter(page).get().first()
      if current > 1 {
        align(center, counter(page).display("1"))
      }
    },
  )
  set text(font: "Times New Roman", size: 14pt, lang: "ru")
  set par(justify: true, first-line-indent: 1.25cm, leading: 0.65em)
  set heading(numbering: "1.1")
  set table(stroke: 0.5pt, inset: 5pt)

  show heading.where(level: 1): it => {
    v(12pt)
    set text(size: 16pt, weight: "bold")
    align(center, it)
    v(6pt)
  }

  show heading.where(level: 2): it => {
    v(8pt)
    set text(size: 14pt, weight: "bold")
    it
    v(4pt)
  }

  title-page(
    university: university,
    faculty: faculty,
    title: title,
    course: course,
    variant: variant,
    author: author,
    group: group,
    teacher: teacher,
    city: city,
    year: year,
  )

  pagebreak()
  outline(title: [Содержание], indent: auto)
  pagebreak()

  body
}
