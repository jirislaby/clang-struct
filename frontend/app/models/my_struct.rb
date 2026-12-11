class MyStruct < ApplicationRecord
  self.inheritance_column = :type_for_ror
  # MyStruct vs reserved Struct
  def self.model_name
    ActiveModel::Name.new(self, nil, "struct")
  end
  self.table_name = 'struct'

  has_many :member, -> { order('begLine, begCol') }, :foreign_key => 'struct'
  belongs_to :source, :foreign_key => 'src'

  # nil in DBs from before the column existed
  def name_kind
    has_attribute?(:nameKind) ? self[:nameKind] : nil
  end

  scope :nomacro, -> { where(:inMacro => 0) }
  scope :nopacked, -> { where(:packed => 0) }
end
