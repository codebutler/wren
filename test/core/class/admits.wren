class Crustacean {
  construct new() {}
}
class Crab is Crustacean {
  construct new() {}
}

// By default a class admits its instances and its subclasses' instances.
System.print(Crustacean.admits(Crab.new())) // expect: true
System.print(Crab.admits(Crustacean.new())) // expect: false
System.print(Num.admits(1)) // expect: true
System.print(Object.admits(null)) // expect: true
System.print(String.admits(1)) // expect: false

// A class may admit more.
class Point {
  static admits(value) { value is Point || value is Map }
  construct new() {}
}
System.print(Point.admits({"x": 1})) // expect: true
System.print(Point.admits(Point.new())) // expect: true
System.print(Point.admits([])) // expect: false
