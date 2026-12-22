^title Class Class

**TODO**

## Methods

### **admits**(value)

Whether a type annotation naming this class admits `value`: whether `value`
is an instance of this class or of a subclass. When an embedder checks
annotations at run time (`WrenConfiguration.checkAnnotations`), an annotated
parameter or result is tested with it.

<pre class="snippet">
class Crustacean {
  construct new() {}
}
class Crab is Crustacean {
  construct new() {}
}

System.print(Crustacean.admits(Crab.new())) //> true
</pre>

A class can admit more by defining `static admits(value)`: a class that
stands for a map with known keys may admit a map.

<pre class="snippet">
class Point {
  static admits(value) { value is Point || value is Map }
}

System.print(Point.admits({"x": 1})) //> true
</pre>

### **name**

The name of the class.

### **supertype**

The superclass of this class.

<pre class="snippet">
class Crustacean {}
class Crab is Crustacean {}

System.print(Crab.supertype) //> Crustacean
</pre>

A class with no explicit superclass implicitly inherits Object:

<pre class="snippet">
System.print(Crustacean.supertype) //> Object
</pre>

Object forms the root of the class hierarchy and has no supertype:

<pre class="snippet">
System.print(Object.supertype) //> null
</pre>