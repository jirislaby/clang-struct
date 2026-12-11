# This file is auto-generated from the current state of the database. Instead
# of editing this file, please use the migrations feature of Active Record to
# incrementally modify your database, and then regenerate this schema definition.
#
# This file is the source Rails uses to define your schema when running `bin/rails
# db:schema:load`. When creating a new database, `bin/rails db:schema:load` tends to
# be faster and is potentially less error prone than running all of your
# migrations from scratch. Old migrations may fail to apply correctly if those
# migrations use external dependencies or application code.
#
# It's strongly recommended that you check this file into your version control system.

ActiveRecord::Schema[8.0].define(version: 0) do
  create_table "config", id: :integer, default: nil, force: :cascade do |t|
    t.text "sha"
    t.text "config"
  end

  create_table "member", id: :integer, default: nil, force: :cascade do |t|
    t.text "name", null: false
    t.integer "struct", null: false
    t.integer "idx", null: false
    t.integer "begLine", null: false
    t.integer "begCol", null: false
    t.integer "endLine"
    t.integer "endCol"
    t.integer "uses", default: 0, null: false
    t.integer "loads", default: 0, null: false
    t.integer "stores", default: 0, null: false
    t.integer "implicit_uses", default: 0, null: false
  end

  create_table "run", id: :integer, default: nil, force: :cascade do |t|
    t.text "version"
    t.text "sha"
    t.text "filter"
    t.integer "config"
    t.integer "skip", null: false
    t.text "timestamp", default: -> { "STRFTIME('%Y-%m-%d %H:%M:%f', 'NOW', 'localtime')" }, null: false
  end

  create_table "source", id: :integer, default: nil, force: :cascade do |t|
    t.text "src", null: false
  end

  create_table "struct", id: :integer, default: nil, force: :cascade do |t|
    t.text "key", null: false
    t.integer "parent"
    t.text "type", null: false
    t.text "name", null: false
    t.text "nameKind", null: false
    t.text "attrs"
    t.integer "packed", null: false
    t.integer "inMacro", null: false
    t.integer "src", null: false
    t.integer "begLine", null: false
    t.integer "begCol", null: false
    t.integer "endLine"
    t.integer "endCol"
    t.index ["name"], name: "struct_name"
  end

  create_table "use", id: :integer, default: nil, force: :cascade do |t|
    t.integer "member", null: false
    t.integer "src", null: false
    t.integer "begLine", null: false
    t.integer "begCol", null: false
    t.integer "endLine"
    t.integer "endCol"
    t.integer "load"
    t.integer "implicit", null: false
  end

  add_foreign_key "member", "struct", column: "struct", on_delete: :cascade
  add_foreign_key "run", "config", column: "config", on_delete: :cascade
  add_foreign_key "struct", "source", column: "src", on_delete: :cascade
  add_foreign_key "struct", "struct", column: "parent", on_delete: :cascade
  add_foreign_key "use", "member", column: "member", on_delete: :cascade
  add_foreign_key "use", "source", column: "src", on_delete: :cascade
end
